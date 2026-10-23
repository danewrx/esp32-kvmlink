#pragma once

#include <stdint.h>

// HID usage codes (USB HID Usage Tables, keyboard page) that KVM profiles use.
// Modifiers are 0xE0..0xE7.
static const uint8_t HID_LCTRL  = 0xE0;
static const uint8_t HID_LSHIFT = 0xE1;
static const uint8_t HID_LALT   = 0xE2;
static const uint8_t HID_RCTRL  = 0xE4;
static const uint8_t HID_RALT   = 0xE6;

static const uint8_t HID_L      = 0x0F;
static const uint8_t HID_1      = 0x1E;
static const uint8_t HID_2      = 0x1F;
static const uint8_t HID_3      = 0x20;
static const uint8_t HID_0      = 0x27;
static const uint8_t HID_TILDE  = 0x35;  // grave/tilde key
static const uint8_t HID_F2     = 0x3B;
static const uint8_t HID_F4     = 0x3D;
static const uint8_t HID_F5     = 0x3E;
static const uint8_t HID_F6     = 0x3F;
static const uint8_t HID_F11    = 0x44;
static const uint8_t HID_PGUP   = 0x4B;
static const uint8_t HID_PGDN   = 0x4E;
static const uint8_t HID_RIGHT  = 0x4F;
static const uint8_t HID_LEFT   = 0x50;
static const uint8_t HID_DOWN   = 0x51;
static const uint8_t HID_UP     = 0x52;
