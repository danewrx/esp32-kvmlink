#pragma once

#include <stdint.h>

#ifndef RECOVERY_HOLD_ACCOUNTS_MS
#define RECOVERY_HOLD_ACCOUNTS_MS 3000UL
#endif
#ifndef RECOVERY_HOLD_ALL_MS
#define RECOVERY_HOLD_ALL_MS 10000UL
#endif

enum class RecoveryAction : uint8_t { None, ResetAccounts, ResetAll };

// Turns raw button readings into a decision, taken when the button is released
class HoldTracker {
 public:
  RecoveryAction update(bool pressed, uint32_t now);

  // 0 = not held long enough, 1 = releasing now resets accounts and keys, 2 = resets everything
  uint8_t stage(uint32_t now) const;

 private:
  bool started_ = false;
  bool armed_ = false;
  bool stable_ = false;
  bool raw_ = false;
  uint32_t rawSince_ = 0;
  uint32_t pressedAt_ = 0;
};

// Watches the BOOT button while the firmware runs (holding it at power-up starts the flasher instead).
void recoveryButtonSetup();
void recoveryButtonLoop();

// Wipe accounts and API keys, or also the saved Wi-Fi settings, then restart into setup.
void recoveryResetAccounts();
void recoveryResetAll();
