export default {
  async fetch(request, env) {
    // CORS headers so GitHub Pages or any HTML file can talk to this Worker
    const corsHeaders = {
      "Access-Control-Allow-Origin": "*",
      "Access-Control-Allow-Methods": "GET, OPTIONS",
      "Access-Control-Allow-Headers": "Content-Type",
    };

    // Handle browser preflight checks
    if (request.method === "OPTIONS") {
      return new Response(null, { headers: corsHeaders });
    }

    const url = new URL(request.url);
    const key = url.searchParams.get("key");

    if (key !== "simplepass") {
      return new Response("Unauthorized", { status: 401, headers: corsHeaders });
    }

    const states = ["OFF", "L1", "L2", "L3", "L4", "L5", "L6", "F1", "F2", "F3", "F4"];

    // 1. Both ESP8266 and your external webpage read the current state here
    if (url.pathname === "/status") {
      const state = (await env.ESP32_STORE.get("led")) || "OFF";
      return new Response(state, {
        headers: {
          ...corsHeaders,
          "Content-Type": "text/plain",
          "Cache-Control": "no-store",
        },
      });
    }

    // 2. Your external webpage sends commands here
    if (url.pathname === "/set") {
      const newState = url.searchParams.get("state");

      if (!states.includes(newState)) {
        return new Response("Invalid state", { status: 400, headers: corsHeaders });
      }

      await env.ESP32_STORE.put("led", newState);
      return new Response("OK", { headers: corsHeaders });
    }

    // 3. Receive button toggle from ESP8266 (/toggle?key=simplepass&val=ON)
    if (url.pathname === "/toggle") {
      const val = url.searchParams.get("val");
      if (val !== "ON" && val !== "OFF") {
        return new Response("Invalid toggle value", { status: 400, headers: corsHeaders });
      }

      await env.ESP32_STORE.put("button_toggle", val);
      return new Response(val, { headers: corsHeaders });
    }

    // 4. Optional: Let your webpage read the button toggle state
    if (url.pathname === "/toggle-status") {
      const val = (await env.ESP32_STORE.get("button_toggle")) || "OFF";
      return new Response(val, {
        headers: {
          ...corsHeaders,
          "Content-Type": "text/plain",
          "Cache-Control": "no-store",
        },
      });
    }

    return new Response("Worker API Ready", { headers: corsHeaders });
  },
};
