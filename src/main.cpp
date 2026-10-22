#include <Arduino.h>
#include "http/api_server.h"
#include "auth/api_key_store.h"
#include "core/config_store.h"
#include "kvm/kvm_keyboard.h"
#include "net/net_services.h"
#include "net/provisioning.h"
#include "device/recovery_button.h"
#include "auth/user_store.h"
#include "core/board.h"
#include "core/watchdog.h"
#include "net/wifi_manager.h"

void setup() {
  Serial.begin(115200);
  delay(1500);
  logResetReason();
  Serial.printf("Board: %s\n", BOARD_NAME);
  configLoad();
  userStoreLoad();
  apiKeyStoreLoad();
  keyboardSetup();
  netServicesSetup();
  wifiSetup();
  provisioningSetup();
  apiSetup();
  recoveryButtonSetup();
  watchdogSetup();
}

void loop() {
  wifiLoop();
  provisioningLoop();
  netServicesLoop();
  apiLoop();
  recoveryButtonLoop();
}
