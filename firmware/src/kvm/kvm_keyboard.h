#pragma once

#include <Arduino.h>

// Starts the USB HID keyboard on the native USB port.
void keyboardSetup();

// True once the USB host has mounted the keyboard.
bool keyboardMounted();

// Taps each of `usages` in turn (a key down for `holdMs`, then up, then a pause of `gapMs`), then releases
// everything. Returns false without typing if the keyboard isn't mounted.
bool typeKeys(const uint8_t *usages, size_t count, uint16_t holdMs, uint16_t gapMs);
