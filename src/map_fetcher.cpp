#include "map_fetcher.h"
#include "config.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h missing - using secrets.example.h placeholders"
#include "secrets.example.h"
#endif

static String urlEncode(const char *str) {
  static const char hex[] = "0123456789ABCDEF";
  String out;
  for (const char *p = str; *p; p++) {
    char c = *p;
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~' || c == ',') out += c;
    else { out += '%'; out += hex[(c >> 4) & 0xF]; out += hex[c & 0xF]; }
  }
  return out;
}

static String buildUrl(const NavState &s) {
  String url = "https://maps.googleapis.com/maps/api/staticmap?size=";
  url += SCREEN_W; url += 'x'; url += SCREEN_H;
  url += "&scale=1&format=jpg-baseline";  // TJpg_Decoder needs baseline JPEG
  url += "&maptype="; url += s.mapType;
  url += "&zoom="; url += s.zoom;
  if (s.mode == CENTER_GPS) {
    char c[40];
    snprintf(c, sizeof(c), "%.6f,%.6f", s.lat, s.lon);
    url += "&center="; url += c;           // marker is drawn locally so it can move between fetches
  } else {
    String a = urlEncode(s.address);
    url += "&center="; url += a;
    url += "&markers=color:red%7C"; url += a;
  }
  url += "&key="; url += GOOGLE_MAPS_API_KEY;
  return url;
}

bool map_fetch(const NavState &s, uint8_t *&buf, size_t &len, String &err) {
  buf = nullptr; len = 0;
  if (strcmp(GOOGLE_MAPS_API_KEY, "YOUR_API_KEY") == 0) { err = "Set GOOGLE_MAPS_API_KEY in include/secrets.h"; return false; }

  WiFiClientSecure client;
  // Skips certificate validation to keep the sketch simple; see README "Security".
  client.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);  // no chunked encoding, so the raw stream is the JPEG
  http.setTimeout(10000);
  if (!http.begin(client, buildUrl(s))) { err = "HTTP begin failed"; return false; }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    err = code > 0 ? "HTTP " + String(code) + ": " + http.getString().substring(0, 120)
                   : "Connection failed: " + http.errorToString(code);
    http.end();
    return false;
  }

  int expected = http.getSize();
  size_t cap = expected > 0 ? (size_t)expected : MAX_JPEG_BYTES;
  if (cap > MAX_JPEG_BYTES) { err = "Map image too large (" + String(expected) + " B)"; http.end(); return false; }
  buf = (uint8_t *)malloc(cap);
  if (!buf) { err = "Out of memory (" + String(cap) + " B)"; http.end(); return false; }

  WiFiClient *stream = http.getStreamPtr();
  uint32_t lastData = millis();
  while (len < cap && (expected < 0 || len < (size_t)expected)) {
    size_t avail = stream->available();
    if (avail) {
      len += stream->readBytes(buf + len, min(avail, cap - len));
      lastData = millis();
    } else if (!stream->connected() || millis() - lastData > 8000) {
      break;
    } else {
      delay(2);
    }
  }
  http.end();

  if (len == 0 || (expected > 0 && len != (size_t)expected)) {
    err = "Download incomplete (" + String(len) + "/" + String(expected) + " B)";
    free(buf); buf = nullptr; len = 0;
    return false;
  }
  return true;
}
