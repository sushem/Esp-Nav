#include "ble_link.h"
#include "config.h"
#include "nav_state.h"
#include <NimBLEDevice.h>

static NimBLECharacteristic *statChar = nullptr;
static volatile bool connected = false;

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *server) override { connected = true; }
  void onDisconnect(NimBLEServer *server) override {
    connected = false;
    NimBLEDevice::startAdvertising();
  }
};

class CmdCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c) override {
    std::string v = c->getValue();
    char reply[64];
    state_command(v.c_str(), reply, sizeof(reply));
    // Don't flood the phone with "ok fix" for every GPS update.
    if (strncmp(reply, "ok fix", 6) != 0) ble_notify(reply);
  }
};

void ble_init() {
  NimBLEDevice::init(DEVICE_NAME);
  NimBLEDevice::setMTU(185);
  NimBLEServer *server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  NimBLEService *svc = server->createService(BLE_SERVICE_UUID);
  NimBLECharacteristic *cmd = svc->createCharacteristic(
      BLE_CMD_CHAR_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR, 128);
  cmd->setCallbacks(new CmdCallbacks());
  statChar = svc->createCharacteristic(BLE_STAT_CHAR_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  statChar->setValue("ready");
  svc->start();

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SERVICE_UUID);
  adv->setScanResponse(true);
  adv->start();
}

bool ble_connected() { return connected; }

void ble_notify(const char *msg) {
  if (!statChar) return;
  statChar->setValue((const uint8_t *)msg, strlen(msg));
  if (connected) statChar->notify();
}
