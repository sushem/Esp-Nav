#pragma once
#include <Arduino.h>

// Where the map is centred.
enum CenterMode : uint8_t {
  CENTER_GPS,      // follow the phone's GPS fix; marker drawn locally
  CENTER_ADDRESS,  // fixed place (address or "lat,lon" text); marker drawn by Google
};

struct NavState {
  // Latest phone GPS fix
  bool     hasFix;
  double   lat, lon;
  float    heading;            // degrees clockwise from north, < 0 if unknown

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

// Parses one text command (from BLE, the web UI or Serial).
//   "<lat>,<lon>[,<heading>]"   GPS fix from the phone
//   "zoom <1-21>|+|-"          change zoom
//   "type roadmap|satellite|terrain|hybrid"
//   "addr <place or lat,lon>"  pin the map to a place
//   "follow"                   go back to following the phone
// Writes a short human-readable reply into `reply`. Thread-safe.
bool state_command(const char *cmd, char *reply, size_t replyLen);
