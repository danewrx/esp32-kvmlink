#pragma once

#include <Arduino.h>

// One KVM hotkey: `modifier` is tapped twice, then each non-zero entry of `keys`.
struct Action {
  const char *id;     // stable API id; desktop scripts depend on these
  const char *label;  // human-readable, UTF-8
  const char *group;  // dashboard section
  uint8_t modifier;   // HID usage code of the modifier (see kvm_keyboard.h)
  uint8_t keys[2];    // HID usage codes; 0 = unused
  const char *confirm;  // dashboard warning shown before running; nullptr = none
};

size_t actionCount();
const Action &actionAt(size_t index);

// Returns nullptr if `id` is not in the table.
const Action *findAction(const char *id);

// Types the action's hotkey sequence. Returns false if the keyboard isn't mounted.
bool runAction(const Action &action);
