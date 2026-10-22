#include "device/recovery_button.h"

#include <Arduino.h>
#include "auth/api_key_store.h"
#include "core/config_store.h"
#include "auth/user_store.h"

static const uint8_t BOOT_BUTTON_GPIO = 0;

// The on-board RGB LED is on GPIO 48 (DevKitC-1 v1.0) or GPIO 38 (v1.1)
static const uint8_t LED_PINS[] = {48, 38};

static HoldTracker tracker;
static uint8_t shownStage = 0;

static void led(uint8_t r, uint8_t g, uint8_t b) {
  for (uint8_t pin : LED_PINS) neopixelWrite(pin, r, g, b);
}

void recoveryButtonSetup() {
  pinMode(BOOT_BUTTON_GPIO, INPUT_PULLUP);
  tracker.update(digitalRead(BOOT_BUTTON_GPIO) == LOW, millis());
}

static void finishAndRestart() {
  led(0, 64, 0);
  delay(700);
  led(0, 0, 0);
  ESP.restart();
}

void recoveryResetAccounts() {
  Serial.println("Recovery: resetting accounts and API keys");
  userStoreReset();
  apiKeyStoreReset();
  finishAndRestart();
}

void recoveryResetAll() {
  Serial.println("Recovery: resetting accounts, API keys and Wi-Fi settings");
  userStoreReset();
  apiKeyStoreReset();
  configReset();
  finishAndRestart();
}

void recoveryButtonLoop() {
  uint32_t now = millis();
  RecoveryAction action = tracker.update(digitalRead(BOOT_BUTTON_GPIO) == LOW, now);

  uint8_t stage = tracker.stage(now);
  if (stage != shownStage) {
    shownStage = stage;
    if (stage == 1) {
      led(64, 24, 0);
      Serial.println("Recovery: release now to reset accounts and API keys (keep holding to reset everything)");
    } else if (stage == 2) {
      led(80, 0, 0);
      Serial.println("Recovery: release now to reset everything, including Wi-Fi settings");
    } else {
      led(0, 0, 0);
    }
  }

  if (action == RecoveryAction::ResetAccounts) recoveryResetAccounts();
  else if (action == RecoveryAction::ResetAll) recoveryResetAll();
}
