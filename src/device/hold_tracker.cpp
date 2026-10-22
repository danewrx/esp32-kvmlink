#include "device/hold_tracker.h"

static const uint32_t DEBOUNCE_MS = 40;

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
