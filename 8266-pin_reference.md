# ESP8266 Vehicle Controller Backup

Complete backup of the ESP8266 firmware, Cloudflare Worker API, control dashboard, and state monitor.

## Included Files
- `esp8266_car_controller/esp8266_car_controller.ino`: ESP8266 firmware using `Ticker` for background LED blinking, SoftwareSerial for MP3-TF-16P audio, and active-HIGH edge-detected pushbutton input.
- `worker.js`: Cloudflare Worker script with KV storage (`ESP32_STORE`) supporting `/status`, `/set`, `/toggle`, and `/toggle-status`.
- `index.html`: Main web dashboard (`controlui-v0.5`) with highway direction reversal and triple-click/long-press `All off` secret trigger (`F3`).
- `monitor.html`: Lightweight status monitor showing both `Worker State` and `Toggle State`.

## Hardware Pinout (Generic ESP8266 / NodeMCU)
| NodeMCU Label | Raw GPIO | Component | Notes |
| :--- | :--- | :--- | :--- |
| **D5** | `14` | Front-Left LED (`LED1`) | With current-limiting resistor to GND |
| **D6** | `12` | Front-Right LED (`LED2`) | With current-limiting resistor to GND |
| **D7** | `13` | Rear-Left LED (`LED3`) | With current-limiting resistor to GND |
| **D8** | `15` | Rear-Right LED (`LED4`) | Must remain LOW at boot (LED + resistor to GND is safe) |
| **D1** | `5` | MP3-TF-16P `TX` | 9600 baud SoftwareSerial RX |
| **D2** | `4` | MP3-TF-16P `RX` | Connect through a 1kΩ resistor to prevent speaker buzz |
| **D0** | `16` | 3-Pin PCB Pushbutton `OUT` | Configured with `INPUT_PULLDOWN_16` (5s cooldown) |
| **D4** | `2` | Onboard Status LED | Leave external pin disconnected (active LOW) |

## SD Card Setup (MP3-TF-16P)
- Format microSD card (32GB or smaller) as **FAT32**.
- Place `0001.mp3` (Horn - `F1`) and `0002.mp3` (Secret audio - `F3`) in the root directory.
