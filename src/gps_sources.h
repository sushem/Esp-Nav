#pragma once
#include <Arduino.h>

// Location sources that keep working with the phone screen off:
// a GPS module on UART2, and NMEA sentences streamed over TCP by a phone app.
void gps_init();
void gps_loop();            // call often from loop()
bool gps_uartActive();      // valid NMEA seen from the module recently
bool gps_tcpConnected();    // connected to the phone's NMEA server
