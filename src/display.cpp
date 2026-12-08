#include "display.h"
#include "config.h"
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>

static TFT_eSPI tft;

static bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (y >= tft.height()) return false;  // stop decoding below the screen
  tft.pushImage(x, y, w, h, bitmap);
  return true;
}

void display_init() {
#ifdef TFT_BL
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
#endif
  tft.init();
  tft.setRotation(0);  // portrait, 240x320
  tft.fillScreen(TFT_BLACK);
  TJpgDec.setJpgScale(1);
  TJpgDec.setSwapBytes(true);
  TJpgDec.setCallback(tftOutput);
}

void display_message(const char *title, const char *detail, uint16_t color) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(title, SCREEN_W / 2, SCREEN_H / 2 - 20, 4);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  // Simple word wrap for the detail line(s), font 2 (~6px/char).
  const int maxChars = (SCREEN_W - 16) / 6;
  String rest = detail ? detail : "";
  int y = SCREEN_H / 2 + 12;
  while (rest.length() && y < SCREEN_H - 10) {
    int cut = rest.length() <= (unsigned)maxChars ? rest.length() : rest.lastIndexOf(' ', maxChars);
    if (cut <= 0) cut = min((int)rest.length(), maxChars);
    tft.drawString(rest.substring(0, cut), SCREEN_W / 2, y, 2);
    rest = rest.substring(cut);
    rest.trim();
    y += 16;
  }
}

bool display_drawJpeg(const uint8_t *buf, size_t len) {
  return TJpgDec.drawJpg(0, 0, buf, len) == JDR_OK;
}

void display_drawMarker(int x, int y, float heading) {
  if (heading < 0) {
    // No heading: blue dot with white ring.
    tft.fillCircle(x, y, 8, TFT_WHITE);
    tft.fillCircle(x, y, 6, TFT_BLUE);
    return;
  }
  // Heading known: arrow pointing in the direction of travel.
  float a = heading * DEG_TO_RAD;
  auto pt = [&](float dist, float ang, int &px, int &py) {
    px = x + dist * sinf(a + ang);
    py = y - dist * cosf(a + ang);
  };
  int x0, y0, x1, y1, x2, y2, x3, y3;
  pt(13, 0, x0, y0);          // tip
  pt(10, 2.5f, x1, y1);       // left back
  pt(4, PI, x2, y2);          // notch
  pt(10, -2.5f, x3, y3);      // right back
  // White outline first, then fill.
  tft.fillCircle(x, y, 9, TFT_WHITE);
  tft.fillTriangle(x0, y0, x1, y1, x2, y2, TFT_BLUE);
  tft.fillTriangle(x0, y0, x3, y3, x2, y2, TFT_BLUE);
}

void display_drawStatus(bool wifi, bool ble, int zoom, const char *mapType, bool pinned,
                        const char *fixSource, bool fixFresh) {
  tft.fillRect(0, 0, SCREEN_W, STATUS_BAR_H, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(wifi ? TFT_GREEN : TFT_RED, TFT_BLACK);
  tft.drawString("WiFi", 3, 3, 1);
  tft.setTextColor(ble ? TFT_CYAN : TFT_DARKGREY, TFT_BLACK);
  tft.drawString("BLE", 33, 3, 1);
  tft.setTextColor(fixFresh ? TFT_YELLOW : TFT_DARKGREY, TFT_BLACK);
  tft.drawString(fixSource, 57, 3, 1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char buf[40];
  snprintf(buf, sizeof(buf), "z%d %s%s", zoom, mapType, pinned ? " PIN" : "");
  tft.setTextDatum(TR_DATUM);
  tft.drawString(buf, SCREEN_W - 3, 3, 1);
}
