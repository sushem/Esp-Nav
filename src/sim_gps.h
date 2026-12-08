#pragma once
// Simulated GPS for the Wokwi build: writes NMEA $GPRMC sentences to UART2 TX.
// diagram.json wires GPIO17 (TX) back to GPIO16 (RX), so they go through the
// same parser as a real GPS module.
void sim_gps_loop();
