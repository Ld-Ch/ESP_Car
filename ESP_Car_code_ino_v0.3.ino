#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <SoftwareSerial.h>
#include <Ticker.h>

// ==========================================
// 1. CONFIGURATION & PINS
// ==========================================
const char* WIFI_SSID     = *********Wlan57";
const char* WIFI_PASSWORD = "********";

const String WORKER_URL   = "https://esp-car.anhenikk-a-cloudflare-9bd.workers.dev";
const String API_KEY      = "simplepass";
const unsigned long POLL_INTERVAL   = 3000; // Poll Cloudflare every 3 seconds
const unsigned long BLINK_INTERVAL  = 200;  // Blinker speed (ms)
const unsigned long BUTTON_COOLDOWN = 5000; // 5-second timeout to prevent double triggers

// LED Pins
const int LED1 = 14; // D5 - Front Left
const int LED2 = 12; // D6 - Front Right
const int LED3 = 13; // D7 - Rear Left
const int LED4 = 15; // D8 - Rear Right

// Button, Status LED & MP3-TF-16P Pins
const int BUTTON_PIN = 16; // D0 -> 3-pin PCB button OUT
const int STATUS_LED = 2;  // D4 -> Onboard ESP8266 LED (active LOW)
const int MP3_RX_PIN = 5;  // D1 -> Connect to MP3-TF-16P TX
const int MP3_TX_PIN = 4;  // D2 -> Connect to MP3-TF-16P RX (via 1k resistor)

// ==========================================
// 2. CLIENTS, TIMERS & STATE TRACKING
// ==========================================
BearSSL::WiFiClientSecure client;
HTTPClient https;
SoftwareSerial mp3Serial(MP3_RX_PIN, MP3_TX_PIN);
Ticker ledTicker;

unsigned long lastPollTime   = 0;
unsigned long lastButtonTime = 0;

volatile bool blinkState = false;
bool buttonToggled = false;
bool audioPlayed   = false;
String currentState = "OFF";
String lightState   = "OFF";
int lastButtonReading = LOW;

// ==========================================
// 3. BACKGROUND LED & MP3 FUNCTIONS
// ==========================================
void allOff() {
  digitalWrite(LED1, LOW);
  digitalWrite(LED2, LOW);
  digitalWrite(LED3, LOW);
  digitalWrite(LED4, LOW);
}

// Runs automatically in the background every 200ms
void updateLights() {
  blinkState = !blinkState;

  if (lightState == "OFF") {
    allOff();
  } else if (lightState == "L1") {
    allOff(); digitalWrite(LED1, HIGH);
  } else if (lightState == "L2") {
    allOff(); digitalWrite(LED2, HIGH);
  } else if (lightState == "L3") {
    allOff(); digitalWrite(LED3, HIGH);
  } else if (lightState == "L4") {
    allOff(); digitalWrite(LED4, HIGH);
  } else if (lightState == "L5") {
    // Left Blinker (LED1 + LED3)
    digitalWrite(LED1, blinkState);
    digitalWrite(LED2, LOW);
    digitalWrite(LED3, blinkState);
    digitalWrite(LED4, LOW);
  } else if (lightState == "L6") {
    // Right Blinker (LED2 + LED4)
    digitalWrite(LED1, LOW);
    digitalWrite(LED2, blinkState);
    digitalWrite(LED3, LOW);
    digitalWrite(LED4, blinkState);
  } else if (lightState == "F2") {
    // Hazards (All 4 LEDs)
    digitalWrite(LED1, blinkState);
    digitalWrite(LED2, blinkState);
    digitalWrite(LED3, blinkState);
    digitalWrite(LED4, blinkState);
  }
}

void sendMP3Command(byte command, byte param1, byte param2) {
  int16_t checksum = -(0xFF + 0x06 + command + 0x00 + param1 + param2);
  byte packet[10] = {
    0x7E, 0xFF, 0x06, command, 0x00, param1, param2,
    (byte)(checksum >> 8), (byte)(checksum & 0xFF), 0xEF
  };
  mp3Serial.write(packet, 10);
}

// ==========================================
// 4. CLOUDFLARE WORKER COMMUNICATION
// ==========================================
void checkWorkerStatus() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    return;
  }

  String fullUrl = WORKER_URL + "/status?key=" + API_KEY;
  if (https.begin(client, fullUrl)) {
    int httpCode = https.GET();
    if (httpCode == HTTP_CODE_OK) {
      String payload = https.getString();
      payload.trim();
      Serial.println("Pulled status: " + payload);

      // Only update lightState if the command is NOT an audio trigger (F1 or F3)
      if (payload != "F1" && payload != "F3") {
        audioPlayed = false;
        lightState = payload;
      }
      currentState = payload;
    } else {
      Serial.printf("HTTP GET failed: %s\n", https.errorToString(httpCode).c_str());
    }
    https.end();
  }
}

void restorePreviousState() {
  if (WiFi.status() != WL_CONNECTED) return;

  String restoreUrl = WORKER_URL + "/set?key=" + API_KEY + "&state=" + lightState;
  if (https.begin(client, restoreUrl)) {
    int httpCode = https.GET();
    if (httpCode == HTTP_CODE_OK) {
      currentState = lightState;
      audioPlayed = false;
      Serial.println("Restored Worker state back to: " + lightState);
    }
    https.end();
  }
}

void sendButtonToggle() {
  buttonToggled = !buttonToggled;
  String toggleVal = buttonToggled ? "ON" : "OFF";

  digitalWrite(STATUS_LED, buttonToggled ? LOW : HIGH);
  Serial.println("Button triggered! Reverse mode: " + toggleVal);

  if (WiFi.status() != WL_CONNECTED) return;

  String toggleUrl = WORKER_URL + "/toggle?key=" + API_KEY + "&val=" + toggleVal;
  if (https.begin(client, toggleUrl)) {
    int httpCode = https.GET();
    if (httpCode == HTTP_CODE_OK) {
      Serial.println("Cloudflare updated toggle to: " + toggleVal);
    }
    https.end();
  }
}

// ==========================================
// 5. SETUP & MAIN LOOP
// ==========================================
void setup() {
  Serial.begin(115200);
  mp3Serial.begin(9600);

  pinMode(LED1, OUTPUT);
  pinMode(LED2, OUTPUT);
  pinMode(LED3, OUTPUT);
  pinMode(LED4, OUTPUT);
  allOff();

  pinMode(BUTTON_PIN, INPUT_PULLDOWN_16);
  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, HIGH);

  // Start background LED timer right away
  ledTicker.attach_ms(BLINK_INTERVAL, updateLights);

  delay(1500);
  sendMP3Command(0x06, 0x00, 0x13); // Volume 19/30

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");

  client.setInsecure();
  https.setReuse(true);
}

void loop() {
  // 1. Check physical button press
  int currentReading = digitalRead(BUTTON_PIN);
  if (currentReading == HIGH && lastButtonReading == LOW) {
    if (lastButtonTime == 0 || millis() - lastButtonTime >= BUTTON_COOLDOWN) {
      lastButtonTime = millis();
      sendButtonToggle();
    }
  }
  lastButtonReading = currentReading;

  // 2. Poll Cloudflare every 3 seconds
  if (millis() - lastPollTime >= POLL_INTERVAL) {
    lastPollTime = millis();
    checkWorkerStatus();
  }

  // 3. Play horn (0001.mp3) when F1 is active
  if (currentState == "F1" && !audioPlayed) {
    Serial.println("F1 active: Playing MP3 track 1...");
    sendMP3Command(0x03, 0x00, 0x01);
    audioPlayed = true;
    restorePreviousState();
  }

  // 4. Play hidden audio (0002.mp3) when F3 is active
  if (currentState == "F3" && !audioPlayed) {
    Serial.println("F3 active: Playing MP3 track 2...");
    sendMP3Command(0x03, 0x00, 0x02);
    audioPlayed = true;
    restorePreviousState();
  }
}
