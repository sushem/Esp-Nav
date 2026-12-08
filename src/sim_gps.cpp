#include "sim_gps.h"
#include "config.h"
#include <Arduino.h>
#include <math.h>

#if defined(SIM_ROUTE) && SIM_ROUTE

#ifndef SIM_START_LAT
#define SIM_START_LAT 40.758000   // Times Square
#define SIM_START_LON -73.985500
#endif
static const double SPEED_MS = 12.0;     // ~43 km/h, so the map re-centres every few fixes at zoom 16
static const uint32_t LEG_SECONDS = 30;  // turn 90° every leg -> drives a square

static void nmeaCoord(char *out, size_t len, double v, bool isLat) {
  double a = fabs(v);
  int deg = (int)a;
  double min = (a - deg) * 60.0;
  snprintf(out, len, isLat ? "%02d%08.5f,%c" : "%03d%08.5f,%c", deg, min,
           isLat ? (v >= 0 ? 'N' : 'S') : (v >= 0 ? 'E' : 'W'));
}

void sim_gps_loop() {
  static uint32_t last = 0;
  static double lat = SIM_START_LAT, lon = SIM_START_LON;
  if (millis() - last < 1000) return;
  last = millis();

  uint32_t t = millis() / 1000;
  double course = fmod(30.0 + 90.0 * (t / LEG_SECONDS), 360.0);
  double rad = course * M_PI / 180.0;
  lat += SPEED_MS * cos(rad) / 111320.0;
  lon += SPEED_MS * sin(rad) / (111320.0 * cos(lat * M_PI / 180.0));

  char la[20], lo[20], body[120], line[136];
  nmeaCoord(la, sizeof(la), lat, true);
  nmeaCoord(lo, sizeof(lo), lon, false);
  snprintf(body, sizeof(body), "GPRMC,%02lu%02lu%02lu.00,A,%s,%s,%.1f,%.1f,081226,,,A",
           (unsigned long)(t / 3600 % 24), (unsigned long)(t / 60 % 60), (unsigned long)(t % 60),
           la, lo, SPEED_MS * 1.943844, course);
  uint8_t cs = 0;
  for (const char *p = body; *p; p++) cs ^= (uint8_t)*p;
  snprintf(line, sizeof(line), "$%s*%02X\r\n", body, cs);
  Serial2.print(line);
}

#else
void sim_gps_loop() {}
#endif
