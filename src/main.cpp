// Esp-Nav: Google Maps on an ESP32 + TFT, driven by your phone.
//
//  phone ──BLE──▶ ESP32  : GPS position, zoom, map type (companion/index.html)
//  phone ◀─WiFi── ESP32  : ESP32 joins the phone's hotspot and downloads
//                          map images from the Google Static Maps API
//
#include <Arduino.h>
#include <WiFi.h>
#include <math.h>
#include <TFT_eSPI.h>  // colour constants
#include "config.h"
#include "nav_state.h"
#include "display.h"
#include "map_fetcher.h"
#include "ble_link.h"
#include "web_ui.h"
#include "gps_sources.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

#ifdef WOKWI
// Wokwi's simulated access point (open, channel 6 connects fastest).
#undef WIFI_SSID
#undef WIFI_PASSWORD
#define WIFI_SSID     "Wokwi-GUEST"
#define WIFI_PASSWORD ""
#define WIFI_CHANNEL  6
#include "sim_gps.h"
#else
#define WIFI_CHANNEL  0   // any
#endif

// What is currently on screen.
static uint8_t *jpeg = nullptr;
static size_t jpegLen = 0;
static NavState drawn;            // state used for the last fetch
static uint32_t drawnPosVersion = 0;
static bool haveMap = false;

static uint32_t lastFetchMs = 0;
static uint32_t nextAllowedFetchMs = 0;
static bool lastWifi = false, lastBle = false;

// Web-Mercator world pixel coordinates at a zoom level (256px tiles, scale=1).
static void worldPx(double lat, double lon, int zoom, double &x, double &y) {
  double siny = sin(lat * M_PI / 180.0);
  siny = fmin(fmax(siny, -0.9999), 0.9999);
  double scale = 256.0 * (double)(1UL << zoom);
  x = scale * (0.5 + lon / 360.0);
  y = scale * (0.5 - log((1 + siny) / (1 - siny)) / (4 * M_PI));
}

// Pixel offset of the phone's position from the centre of the drawn map.
static void markerOffset(const NavState &s, double &dx, double &dy) {
  double cx, cy, px, py;
  worldPx(drawn.lat, drawn.lon, drawn.zoom, cx, cy);
  worldPx(s.lat, s.lon, drawn.zoom, px, py);
  dx = px - cx; dy = py - cy;
}

static void drawOverlay(const NavState &s) {
  if (drawn.mode == CENTER_GPS && s.hasFix) {
    double dx, dy;
    markerOffset(s, dx, dy);
    display_drawMarker(SCREEN_W / 2 + (int)lround(dx), SCREEN_H / 2 + (int)lround(dy), s.heading);
  }
  // Show where the fix came from; grey it out once it is stale.
  bool fresh = s.hasFix && millis() - s.fixMs < SOURCE_STALE_MS;
  display_drawStatus(WiFi.isConnected(), ble_connected(), drawn.zoom, drawn.mapType, s.pinned,
                     s.hasFix ? state_sourceName(s.source) : "-", fresh);
}

static void redrawFromCache(const NavState &s) {
  if (!haveMap) return;
  display_drawJpeg(jpeg, jpegLen);
  drawOverlay(s);
  drawnPosVersion = s.posVersion;
}

static void fetchAndDraw(const NavState &s) {
  if (s.mode == CENTER_GPS && !s.hasFix) return;
  lastFetchMs = millis();
  nextAllowedFetchMs = lastFetchMs + MIN_FETCH_INTERVAL_MS;

  // Free the old image first: there's no PSRAM, so we can't hold two.
  web_setCurrentMap(nullptr, 0);
  free(jpeg); jpeg = nullptr; jpegLen = 0; haveMap = false;

  uint8_t *buf; size_t len; String err;
  uint32_t t0 = millis();
  if (!map_fetch(s, buf, len, err)) {
    Serial.printf("[map] fetch failed: %s\n", err.c_str());
    display_message("Map error", err.c_str(), TFT_RED);
    ble_notify(("err " + err).substring(0, 60).c_str());
    nextAllowedFetchMs = millis() + RETRY_AFTER_ERROR_MS;
    drawn = s;  // remember what we tried so we don't loop on the same request
    return;
  }
  jpeg = buf; jpegLen = len; haveMap = true;
  drawn = s;
  web_setCurrentMap(jpeg, jpegLen);
  if (!display_drawJpeg(jpeg, jpegLen)) Serial.println("[map] JPEG decode failed");
  drawOverlay(s);
  drawnPosVersion = s.posVersion;
  Serial.printf("[map] %u bytes in %lu ms, heap %u\n", (unsigned)len, millis() - t0, ESP.getFreeHeap());
}

static void handleSerial() {
  static char line[128];
  static size_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (n) {
        line[n] = 0; n = 0;
        char reply[64];
        state_command(line, reply, sizeof(reply));
        Serial.println(reply);
      }
    } else if (n < sizeof(line) - 1) {
      line[n++] = c;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nEsp-Nav starting");

  state_init();
  display_init();
  display_message("Esp-Nav", "Connecting to Wi-Fi \"" WIFI_SSID "\"...", TFT_WHITE);

#ifndef WOKWI
  ble_init();   // Wokwi doesn't simulate Bluetooth
#endif
  gps_init();
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, WIFI_CHANNEL);
  web_init();

  drawn.viewVersion = 0;  // force the first fetch
}

void loop() {
  handleSerial();
#ifdef WOKWI
  sim_gps_loop();
#endif
  gps_loop();
  web_handle();

  bool wifi = WiFi.isConnected();
  bool ble = ble_connected();
  NavState s = state_snapshot();

  if (wifi != lastWifi) {
    lastWifi = wifi;
    if (wifi) {
      Serial.printf("[wifi] connected, IP %s  (http://espnav.local)\n", WiFi.localIP().toString().c_str());
      nextAllowedFetchMs = 0;
      drawn.viewVersion = 0;  // fetch now
    } else {
      display_message("No Wi-Fi", "Turn on your phone's hotspot \"" WIFI_SSID "\"", TFT_ORANGE);
      haveMap = false;
    }
  }
  if (ble != lastBle) {
    lastBle = ble;
    Serial.printf("[ble] %s\n", ble ? "phone connected" : "phone disconnected");
    if (haveMap) drawOverlay(s);
  }
  static FixSource lastSrc = SRC_NONE;
  static bool lastFresh = false;
  bool fresh = s.hasFix && millis() - s.fixMs < SOURCE_STALE_MS;
  if (s.source != lastSrc) Serial.printf("[loc] source -> %s\n", state_sourceName(s.source));
  if (haveMap && (s.source != lastSrc || fresh != lastFresh)) drawOverlay(s);
  lastSrc = s.source; lastFresh = fresh;

  if (!wifi) { delay(20); return; }

  bool viewChanged = s.viewVersion != drawn.viewVersion;
  bool moved = s.posVersion != drawnPosVersion;
  bool canFetch = (int32_t)(millis() - nextAllowedFetchMs) >= 0;

  if (viewChanged) {
    if (s.mode == CENTER_GPS && !s.hasFix) {
      // Shouldn't normally happen, but never leave a stale screen without saying why.
      display_message("Waiting for GPS", "Wire a GPS module, start an NMEA app on the phone, or open the companion page.", TFT_CYAN);
      drawn.viewVersion = s.viewVersion;
    } else if (canFetch) {
      fetchAndDraw(s);
    }
  } else if (moved && drawn.mode == CENTER_GPS && s.hasFix) {
    double dx, dy;
    markerOffset(s, dx, dy);
    bool offCentre = fabs(dx) > RECENTER_MARGIN_PX || fabs(dy) > RECENTER_MARGIN_PX;
    if (offCentre && canFetch) fetchAndDraw(s);
    else if (!offCentre) redrawFromCache(s);  // just move the marker
  } else if (!haveMap && canFetch && millis() - lastFetchMs > RETRY_AFTER_ERROR_MS) {
    fetchAndDraw(s);  // retry after an error
  }

  delay(10);
}
