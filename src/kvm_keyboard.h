#pragma once

#include <Arduino.h>

// HID usage codes for the modifiers (0xE0..0xE7)
static const uint8_t RCTRL = 0xE4;
static const uint8_t RALT  = 0xE6;

// Starts the USB HID keyboard on the native USB port.
void keyboardSetup();

// True once the USB host has mounted the keyboard.
bool keyboardMounted();

// Taps `modifier` twice, then each of `keys` in turn (up to two), then releases
// everything. Returns false without typing if the keyboard isn't mounted.
bool typeSequence(uint8_t modifier, const uint8_t *keys, size_t count);
