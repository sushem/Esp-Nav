#pragma once
#include <Arduino.h>

void web_init();
void web_handle();
// Lets the web UI serve the map currently on screen at /map.jpg.
void web_setCurrentMap(const uint8_t *buf, size_t len);
