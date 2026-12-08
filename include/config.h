#pragma once

// ---------- Device ----------
#define DEVICE_NAME      "EspNav"          // BLE name and mDNS host (http://espnav.local)

// ---------- Screen (must match TFT_WIDTH/TFT_HEIGHT in platformio.ini) ----------
#define SCREEN_W         240
#define SCREEN_H         320
#define STATUS_BAR_H     14

// ---------- Map defaults ----------
#define DEFAULT_ADDRESS  "Times Square, New York"  // shown until the phone sends a GPS fix
#define DEFAULT_ZOOM     16
#define DEFAULT_MAPTYPE  "roadmap"                 // roadmap | satellite | terrain | hybrid

// ---------- Refresh behaviour ----------
#define MIN_FETCH_INTERVAL_MS  3000   // never hit the API more often than this
#define RETRY_AFTER_ERROR_MS   10000
#define RECENTER_MARGIN_PX     50     // fetch a new map once the marker drifts this far from centre
#define MAX_JPEG_BYTES         (90 * 1024)

// ---------- BLE (must match companion/index.html) ----------
#define BLE_SERVICE_UUID   "8f1c0001-5b3a-4c8e-9d2f-1a2b3c4d5e6f"
#define BLE_CMD_CHAR_UUID  "8f1c0002-5b3a-4c8e-9d2f-1a2b3c4d5e6f"  // phone -> ESP32 (write)
#define BLE_STAT_CHAR_UUID "8f1c0003-5b3a-4c8e-9d2f-1a2b3c4d5e6f"  // ESP32 -> phone (notify)

// ---------- Location sources ----------
// Every source can be on at once. A fix from a higher-priority source wins,
// and a lower-priority one takes over after SOURCE_STALE_MS without a fix.
//   priority: GPS module (UART) > NMEA over TCP (phone app) > BLE/web/serial
#define SOURCE_STALE_MS   5000

// GPS module (NEO-6M/7M/8M or any NMEA receiver) on UART2.
// Works with the phone screen off: the phone only provides the hotspot.
#ifndef ENABLE_GPS_UART
#define ENABLE_GPS_UART   1
#endif
#define GPS_UART_RX_PIN   16    // ESP32 RX  <- GPS TX
#define GPS_UART_TX_PIN   17    // ESP32 TX  -> GPS RX (optional)
#define GPS_UART_BAUD     9600

// NMEA over TCP from a phone app that keeps running in the background
// (e.g. GPS2IP on iOS, Share GPS on Android). The ESP32 connects to it.
#ifndef ENABLE_NMEA_TCP
#define ENABLE_NMEA_TCP   1
#endif
#define NMEA_TCP_HOST     ""    // "" = the Wi-Fi gateway, i.e. the phone running the hotspot
#define NMEA_TCP_PORT     11123 // must match the port set in the phone app
