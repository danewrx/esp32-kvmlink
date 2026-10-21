#include <Arduino.h>
#include "api_server.h"
#include "api_key_store.h"
#include "config_store.h"
#include "kvm_keyboard.h"
#include "net_services.h"
#include "provisioning.h"
#include "recovery_button.h"
#include "user_store.h"
#include "watchdog.h"
#include "wifi_manager.h"

void setup() {
  Serial.begin(115200);
  delay(1500);
  logResetReason();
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
