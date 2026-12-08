#pragma once
#include <Arduino.h>

// Where the map is centred.
// Where GPS fixes come from, in increasing priority.
enum FixSource : uint8_t {
  SRC_NONE = 0,
  SRC_APP,       // BLE companion page, web UI or Serial
  SRC_NMEA_TCP,  // phone app streaming NMEA over the hotspot
  SRC_GPS_UART,  // GPS module wired to the ESP32
};
const char *state_sourceName(FixSource src);

enum CenterMode : uint8_t {
  CENTER_GPS,      // follow the phone's GPS fix; marker drawn locally
  CENTER_ADDRESS,  // fixed place (address or "lat,lon" text); marker drawn by Google
};

struct NavState {
  // Latest phone GPS fix
  bool     hasFix;
  double   lat, lon;
  float    heading;            // degrees clockwise from north, < 0 if unknown
  FixSource source;            // who supplied the latest fix
  uint32_t fixMs;              // millis() of the latest fix

  CenterMode mode;
  bool     pinned;             // user picked a place; GPS fixes no longer move the view
  char     address[96];

  uint8_t  zoom;               // 1..21
  char     mapType[12];

  uint32_t posVersion;         // bumps on every GPS fix
  uint32_t viewVersion;        // bumps when zoom / type / centre mode / address change
};

void     state_init();
NavState state_snapshot();

// Reports a GPS fix. Ignored if a higher-priority source has a recent fix.
// Returns true if the fix was accepted. Thread-safe.
bool state_setFix(double lat, double lon, float heading, FixSource src);

// Parses one text command (from BLE, the web UI or Serial).
//   "<lat>,<lon>[,<heading>]"   GPS fix from the phone
//   "zoom <1-21>|+|-"          change zoom
//   "type roadmap|satellite|terrain|hybrid"
//   "addr <place or lat,lon>"  pin the map to a place
//   "follow"                   go back to following the phone
// Writes a short human-readable reply into `reply`. Thread-safe.
bool state_command(const char *cmd, char *reply, size_t replyLen);
