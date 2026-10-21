#include "recovery_button.h"

#include <Arduino.h>
#include "api_key_store.h"
#include "config_store.h"
#include "user_store.h"

static const uint8_t BOOT_BUTTON_GPIO = 0;
static const uint32_t DEBOUNCE_MS = 40;

// The on-board RGB LED is on GPIO 48 (DevKitC-1 v1.0) or GPIO 38 (v1.1)
static const uint8_t LED_PINS[] = {48, 38};

RecoveryAction HoldTracker::update(bool pressed, uint32_t now) {
  if (!started_) {
    started_ = true;
    raw_ = stable_ = pressed;
    rawSince_ = now;
    armed_ = !pressed;
    return RecoveryAction::None;
  }

  if (pressed != raw_) {
    raw_ = pressed;
    rawSince_ = now;
  }
  if (raw_ == stable_ || (uint32_t)(now - rawSince_) < DEBOUNCE_MS) return RecoveryAction::None;

  stable_ = raw_;
  if (stable_) {
    pressedAt_ = rawSince_;
    return RecoveryAction::None;
  }

  bool wasArmed = armed_;
  armed_ = true;
  if (!wasArmed) return RecoveryAction::None;

  uint32_t held = rawSince_ - pressedAt_;
  if (held >= RECOVERY_HOLD_ALL_MS) return RecoveryAction::ResetAll;
  if (held >= RECOVERY_HOLD_ACCOUNTS_MS) return RecoveryAction::ResetAccounts;
  return RecoveryAction::None;
}

uint8_t HoldTracker::stage(uint32_t now) const {
  if (!stable_ || !armed_) return 0;
  uint32_t held = now - pressedAt_;
  if (held >= RECOVERY_HOLD_ALL_MS) return 2;
  if (held >= RECOVERY_HOLD_ACCOUNTS_MS) return 1;
  return 0;
}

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
