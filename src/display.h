#pragma once
#include <Arduino.h>

void display_init();
void display_message(const char *title, const char *detail, uint16_t color);
bool display_drawJpeg(const uint8_t *buf, size_t len);
void display_drawMarker(int x, int y, float heading);
void display_drawStatus(bool wifi, bool ble, int zoom, const char *mapType, bool pinned,
                        const char *fixSource, bool fixFresh);
