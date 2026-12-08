#include "nav_state.h"
#include "config.h"

static NavState s;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void state_init() {
  memset(&s, 0, sizeof(s));
  s.heading = -1;
  s.mode = CENTER_ADDRESS;
  strlcpy(s.address, DEFAULT_ADDRESS, sizeof(s.address));
  s.zoom = DEFAULT_ZOOM;
  strlcpy(s.mapType, DEFAULT_MAPTYPE, sizeof(s.mapType));
  s.viewVersion = 1;
}

NavState state_snapshot() {
  portENTER_CRITICAL(&mux);
  NavState copy = s;
  portEXIT_CRITICAL(&mux);
  return copy;
}

static bool startsWith(const char *str, const char *prefix) {
  return strncasecmp(str, prefix, strlen(prefix)) == 0;
}

static bool parseFix(const char *cmd, double &lat, double &lon, float &heading) {
  char *end;
  lat = strtod(cmd, &end);
  if (end == cmd || *end != ',') return false;
  const char *p = end + 1;
  lon = strtod(p, &end);
  if (end == p) return false;
  heading = -1;
  if (*end == ',') {
    p = end + 1;
    float h = strtof(p, &end);
    if (end != p) heading = h;
  }
  while (*end == ' ' || *end == '\r' || *end == '\n') end++;
  if (*end != '\0') return false;
  return lat >= -85.0 && lat <= 85.0 && lon >= -180.0 && lon <= 180.0;
}

const char *state_sourceName(FixSource src) {
  switch (src) {
    case SRC_APP:      return "APP";
    case SRC_NMEA_TCP: return "NMEA";
    case SRC_GPS_UART: return "GPS";
    default:           return "-";
  }
}

bool state_setFix(double lat, double lon, float heading, FixSource src) {
  uint32_t now = millis();
  portENTER_CRITICAL(&mux);
  bool accept = src >= s.source || now - s.fixMs > SOURCE_STALE_MS;
  if (accept) {
    s.hasFix = true; s.lat = lat; s.lon = lon; s.heading = heading;
    s.source = src; s.fixMs = now;
    s.posVersion++;
    if (!s.pinned && s.mode != CENTER_GPS) { s.mode = CENTER_GPS; s.viewVersion++; }
  }
  portEXIT_CRITICAL(&mux);
  return accept;
}

bool state_command(const char *raw, char *reply, size_t replyLen) {
  // Trim leading whitespace and copy so we can strip the trailing newline.
  while (*raw == ' ') raw++;
  char cmd[128];
  strlcpy(cmd, raw, sizeof(cmd));
  for (int i = strlen(cmd) - 1; i >= 0 && (cmd[i] == '\n' || cmd[i] == '\r' || cmd[i] == ' '); i--) cmd[i] = 0;
  if (!cmd[0]) { snprintf(reply, replyLen, "err empty"); return false; }

  double lat, lon; float heading;
  if (parseFix(cmd, lat, lon, heading)) {
    bool used = state_setFix(lat, lon, heading, SRC_APP);
    snprintf(reply, replyLen, used ? "ok fix" : "ok fix (GPS module/NMEA has priority)");
    return true;
  }

  if (startsWith(cmd, "zoom")) {
    const char *arg = cmd + 4;
    while (*arg == ' ') arg++;
    portENTER_CRITICAL(&mux);
    int z = s.zoom;
    if (*arg == '+') z++;
    else if (*arg == '-') z--;
    else z = atoi(arg);
    z = constrain(z, 1, 21);
    bool changed = z != s.zoom;
    s.zoom = z;
    if (changed) s.viewVersion++;
    portEXIT_CRITICAL(&mux);
    snprintf(reply, replyLen, "ok zoom %d", z);
    return true;
  }

  if (startsWith(cmd, "type ")) {
    const char *arg = cmd + 5;
    static const char *types[] = {"roadmap", "satellite", "terrain", "hybrid"};
    for (auto t : types) {
      if (strcasecmp(arg, t) == 0) {
        portENTER_CRITICAL(&mux);
        if (strcmp(s.mapType, t) != 0) { strlcpy(s.mapType, t, sizeof(s.mapType)); s.viewVersion++; }
        portEXIT_CRITICAL(&mux);
        snprintf(reply, replyLen, "ok type %s", t);
        return true;
      }
    }
    snprintf(reply, replyLen, "err unknown map type");
    return false;
  }

  if (startsWith(cmd, "addr ")) {
    const char *arg = cmd + 5;
    while (*arg == ' ') arg++;
    if (!*arg) { snprintf(reply, replyLen, "err empty address"); return false; }
    portENTER_CRITICAL(&mux);
    strlcpy(s.address, arg, sizeof(s.address));
    s.mode = CENTER_ADDRESS; s.pinned = true;
    s.viewVersion++;
    portEXIT_CRITICAL(&mux);
    snprintf(reply, replyLen, "ok addr");
    return true;
  }

  if (strcasecmp(cmd, "follow") == 0) {
    portENTER_CRITICAL(&mux);
    s.pinned = false;
    if (s.hasFix && s.mode != CENTER_GPS) { s.mode = CENTER_GPS; s.viewVersion++; }
    bool fix = s.hasFix;
    portEXIT_CRITICAL(&mux);
    snprintf(reply, replyLen, fix ? "ok follow" : "ok follow (waiting for fix)");
    return true;
  }

  snprintf(reply, replyLen, "err unknown command");
  return false;
}
