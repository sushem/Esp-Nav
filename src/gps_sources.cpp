#include "gps_sources.h"
#include "config.h"
#include "nav_state.h"
#include <WiFi.h>
#include <TinyGPSPlus.h>
#include <algorithm>

// Below this speed the GPS course is noise, so no heading arrow.
static const double MIN_HEADING_KMPH = 2.5;

static void feed(TinyGPSPlus &gps, char c, FixSource src) {
  if (!gps.encode(c)) return;               // sentence not complete yet
  if (!gps.location.isUpdated() || !gps.location.isValid()) return;
  float heading = -1;
  if (gps.course.isValid() && gps.speed.isValid() && gps.speed.kmph() >= MIN_HEADING_KMPH)
    heading = gps.course.deg();
  state_setFix(gps.location.lat(), gps.location.lng(), heading, src);
}

// ---------------- GPS module on UART2 ----------------
#if ENABLE_GPS_UART
static TinyGPSPlus uartGps;
static uint32_t lastUartSentenceMs = 0;
static uint32_t lastPassed = 0;
#endif

// ---------------- NMEA over TCP ----------------
#if ENABLE_NMEA_TCP
static TinyGPSPlus tcpGps;
static WiFiClient nmea;
static uint32_t nextConnectMs = 0;
static uint32_t backoffMs = 2000;
static uint32_t lastTcpDataMs = 0;
#endif

void gps_init() {
#if ENABLE_GPS_UART
  Serial2.begin(GPS_UART_BAUD, SERIAL_8N1, GPS_UART_RX_PIN, GPS_UART_TX_PIN);
#endif
}

#if ENABLE_NMEA_TCP
static void tcpLoop() {
  if (!WiFi.isConnected()) {
    if (nmea.connected()) nmea.stop();
    return;
  }
  if (!nmea.connected()) {
    if ((int32_t)(millis() - nextConnectMs) < 0) return;
    IPAddress host;
    bool ok = strlen(NMEA_TCP_HOST) ? WiFi.hostByName(NMEA_TCP_HOST, host) : (host = WiFi.gatewayIP(), true);
    // Short timeout: if the phone app isn't running the port is closed and this fails fast,
    // but don't let an unreachable host stall the main loop.
    if (ok && nmea.connect(host, NMEA_TCP_PORT, 800)) {
      Serial.printf("[nmea] connected to %s:%d\n", host.toString().c_str(), NMEA_TCP_PORT);
      backoffMs = 2000;
      lastTcpDataMs = millis();
    } else {
      backoffMs = std::min<uint32_t>(backoffMs * 2, 30000);
    }
    nextConnectMs = millis() + backoffMs;
    return;
  }
  int n = 0;
  while (nmea.available() && n++ < 512) {
    feed(tcpGps, nmea.read(), SRC_NMEA_TCP);
    lastTcpDataMs = millis();
  }
  // Phone app paused or the screen-off killed it: drop and reconnect.
  if (millis() - lastTcpDataMs > 15000) {
    Serial.println("[nmea] no data for 15 s, reconnecting");
    nmea.stop();
    nextConnectMs = millis() + 1000;
  }
}
#endif

void gps_loop() {
#if ENABLE_GPS_UART
  int n = 0;
  while (Serial2.available() && n++ < 512) feed(uartGps, Serial2.read(), SRC_GPS_UART);
  if (uartGps.passedChecksum() != lastPassed) {
    lastPassed = uartGps.passedChecksum();
    lastUartSentenceMs = millis();
  }
#endif
#if ENABLE_NMEA_TCP
  tcpLoop();
#endif
}

bool gps_uartActive() {
#if ENABLE_GPS_UART
  return lastUartSentenceMs && millis() - lastUartSentenceMs < 3000;
#else
  return false;
#endif
}

bool gps_tcpConnected() {
#if ENABLE_NMEA_TCP
  return nmea.connected();
#else
  return false;
#endif
}
