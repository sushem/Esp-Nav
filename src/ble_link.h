#pragma once

void ble_init();
bool ble_connected();
void ble_notify(const char *msg);  // send a status line to the phone
