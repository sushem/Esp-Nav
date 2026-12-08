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
