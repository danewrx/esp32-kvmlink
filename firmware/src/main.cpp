#include <Arduino.h>
#include "http/api_server.h"
#include "auth/api_key_store.h"
#include "core/config_store.h"
#include "kvm/driver.h"
#include "kvm/profiles.h"
#include "kvm/profile_store.h"
#include "net/net_services.h"
#include "net/provisioning.h"
#include "device/recovery_button.h"
#include "auth/user_store.h"
#include "core/board.h"
#include "core/watchdog.h"
#include "net/wifi_manager.h"
#include "net/firmware_update.h"

void setup() {
  Serial.begin(115200);
  delay(1500);
  logResetReason();
  Serial.printf("Board: %s\n", BOARD_NAME);
  configLoad();
  kvmStoreLoad();
  if (configKvmProfile().length() && !kvmSelectProfile(configKvmProfile().c_str())) {
    Serial.printf("KVM: unknown profile \"%s\", using %s\n", configKvmProfile().c_str(), kvmProfile().id);
    if (!configSetKvmProfile(kvmProfile().id)) Serial.println("KVM: fallback selection could not be saved");
  }
  Serial.printf("KVM: %s\n", kvmProfile().name);
  userStoreLoad();
  apiKeyStoreLoad();
  kvmSetup();
  netServicesSetup();
  wifiSetup();
  provisioningSetup();
  apiSetup();
  recoveryButtonSetup();
  watchdogSetup();
  firmwareUpdateSetup();
}

void loop() {
  wifiLoop();
  provisioningLoop();
  netServicesLoop();
  apiLoop();
  recoveryButtonLoop();
  firmwareUpdateLoop();
}
