#include "device/recovery_button.h"

#include <Arduino.h>
#include "auth/api_key_store.h"
#include "core/board.h"
#include "core/config_store.h"
#include "kvm/profile_store.h"
#include "auth/user_store.h"
#include "device/status_led.h"
#include "net/firmware_update.h"

static HoldTracker tracker;
static uint8_t shownStage = 0;

void recoveryButtonSetup() {
  statusLedSetup();
  pinMode(BOARD_BOOT_BUTTON_GPIO, INPUT_PULLUP);
  tracker.update(digitalRead(BOARD_BOOT_BUTTON_GPIO) == LOW, millis());
}

static void finishAndRestart() {
  statusLedSet(0, 64, 0);
  delay(700);
  statusLedSet(0, 0, 0);
  ESP.restart();
}

void recoveryResetAccounts() {
  Serial.println("Recovery: resetting accounts and API keys");
  firmwareUpdateClearAutomatic();
  userStoreReset();
  apiKeyStoreReset();
  finishAndRestart();
}

void recoveryResetAll() {
  Serial.println("Recovery: resetting accounts, API keys and Wi-Fi settings");
  firmwareUpdateClearAutomatic();
  userStoreReset();
  apiKeyStoreReset();
  configReset();
  kvmStoreReset();
  finishAndRestart();
}

void recoveryButtonLoop() {
  uint32_t now = millis();
  RecoveryAction action = tracker.update(digitalRead(BOARD_BOOT_BUTTON_GPIO) == LOW, now);

  uint8_t stage = tracker.stage(now);
  if (stage != shownStage) {
    shownStage = stage;
    if (stage == 1) {
      statusLedSet(64, 24, 0);
      Serial.println("Recovery: release now to reset accounts and API keys (keep holding to reset everything)");
    } else if (stage == 2) {
      statusLedSet(80, 0, 0);
      Serial.println("Recovery: release now to reset everything, including Wi-Fi settings");
    } else {
      statusLedSet(0, 0, 0);
    }
  }

  if (action == RecoveryAction::ResetAccounts) recoveryResetAccounts();
  else if (action == RecoveryAction::ResetAll) recoveryResetAll();
}
