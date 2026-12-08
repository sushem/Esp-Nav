#pragma once
#include <Arduino.h>
#include "nav_state.h"

// Downloads a Google Static Maps JPEG for the given state into `buf`
// (allocated here, caller frees with free()). On failure fills `err`.
bool map_fetch(const NavState &s, uint8_t *&buf, size_t &len, String &err);
