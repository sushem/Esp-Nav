#include "web_ui.h"
#include "config.h"
#include "nav_state.h"
#include "ble_link.h"
#include "gps_sources.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

static WebServer server(80);
static const uint8_t *mapBuf = nullptr;
static size_t mapLen = 0;

static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta name=viewport content="width=device-width,initial-scale=1">
<title>Esp-Nav</title><style>
body{font-family:system-ui,sans-serif;max-width:420px;margin:auto;padding:12px;background:#111;color:#eee}
input,select,button{font-size:16px;padding:8px;margin:4px 0;border-radius:6px;border:1px solid #444;background:#222;color:#eee}
input{width:calc(100% - 20px)}button{cursor:pointer}.row{display:flex;gap:6px;flex-wrap:wrap}
img{width:240px;border:1px solid #444;display:block;margin:10px auto}#msg{color:#8c8;min-height:1.2em}
</style></head><body>
<h2>Esp-Nav</h2>
<input id=addr placeholder="Address or lat,lon"><div class=row>
<button onclick="send('addr '+addr.value)">Show place</button>
<button onclick="send('follow')">Follow phone</button></div>
<div class=row><button onclick="send('zoom -')">Zoom -</button><button onclick="send('zoom +')">Zoom +</button>
<select onchange="send('type '+this.value)"><option>roadmap<option>satellite<option>terrain<option>hybrid</select></div>
<div id=msg></div><img id=map src="/map.jpg">
<script>
async function send(c){const r=await fetch('/cmd?c='+encodeURIComponent(c));msg.textContent=await r.text();
setTimeout(()=>map.src='/map.jpg?'+Date.now(),4000)}
</script></body></html>)HTML";

static void handleCmd() {
  char reply[64];
  bool ok = state_command(server.arg("c").c_str(), reply, sizeof(reply));
  server.send(ok ? 200 : 400, "text/plain", reply);
}

static void handleStatus() {
  NavState s = state_snapshot();
  char json[384];
  snprintf(json, sizeof(json),
           "{\"mode\":\"%s\",\"pinned\":%s,\"hasFix\":%s,\"lat\":%.6f,\"lon\":%.6f,"
           "\"source\":\"%s\",\"fixAgeMs\":%lu,\"gpsModule\":%s,\"nmeaTcp\":%s,"
           "\"zoom\":%d,\"type\":\"%s\",\"ble\":%s,\"heap\":%u}",
           s.mode == CENTER_GPS ? "gps" : "address", s.pinned ? "true" : "false",
           s.hasFix ? "true" : "false", s.lat, s.lon,
           state_sourceName(s.source), s.hasFix ? (unsigned long)(millis() - s.fixMs) : 0UL,
           gps_uartActive() ? "true" : "false", gps_tcpConnected() ? "true" : "false", s.zoom, s.mapType,
           ble_connected() ? "true" : "false", (unsigned)ESP.getFreeHeap());
  server.send(200, "application/json", json);
}

static void handleMap() {
  if (!mapBuf || !mapLen) { server.send(404, "text/plain", "no map yet"); return; }
  server.setContentLength(mapLen);
  server.send(200, "image/jpeg", "");
  server.sendContent((const char *)mapBuf, mapLen);
}

void web_init() {
  server.on("/", [] { server.send_P(200, "text/html", PAGE); });
  server.on("/cmd", handleCmd);
  server.on("/status", handleStatus);
  server.on("/map.jpg", handleMap);
  server.begin();
}

void web_handle() {
  static bool mdnsStarted = false;
  if (!mdnsStarted && WiFi.isConnected()) {
    mdnsStarted = MDNS.begin("espnav");
    if (mdnsStarted) MDNS.addService("http", "tcp", 80);
  }
  server.handleClient();
}

void web_setCurrentMap(const uint8_t *buf, size_t len) { mapBuf = buf; mapLen = len; }
