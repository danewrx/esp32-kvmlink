#include "actions.h"

#include <string.h>
#include "kvm_keyboard.h"

// HID usage codes (USB HID Usage Tables, keyboard page)
static const uint8_t K_L     = 0x0F;
static const uint8_t K_1     = 0x1E;
static const uint8_t K_2     = 0x1F;
static const uint8_t K_3     = 0x20;
static const uint8_t K_0     = 0x27;
static const uint8_t K_TILDE = 0x35;  // grave/tilde key
static const uint8_t K_F2    = 0x3B;
static const uint8_t K_F4    = 0x3D;
static const uint8_t K_F5    = 0x3E;
static const uint8_t K_F6    = 0x3F;
static const uint8_t K_F11   = 0x44;
static const uint8_t K_PGUP  = 0x4B;
static const uint8_t K_PGDN  = 0x4E;
static const uint8_t K_RIGHT = 0x4F;
static const uint8_t K_LEFT  = 0x50;

// Hotkeys from the TESmart DKS202-M24 manual, section 10.3.
static const Action ACTIONS[] = {
  {"pc1",         "Select PC 1",                    RCTRL, {K_1}},
  {"pc2",         "Select PC 2",                    RCTRL, {K_2}},
  {"prev",        "Previous input port",            RCTRL, {K_PGUP}},
  {"next",        "Next input port",                RCTRL, {K_PGDN}},
  {"mon1",        "Keyboard/mouse to monitor 1",    RCTRL, {K_LEFT}},
  {"mon2",        "Keyboard/mouse to monitor 2",    RCTRL, {K_RIGHT}},
  {"focus",       "Switch keyboard/mouse focus",    RALT,  {}},
  {"follow",      "Toggle follow mode",             RCTRL, {K_TILDE}},
  {"usb-audio",   "Switch USB/audio channel",       RCTRL, {K_0}},
  {"km-mode",     "Toggle keyboard/mouse mode",     RCTRL, {K_F2}},
  {"network",     "Toggle built-in network card",   RCTRL, {K_F4}},
  {"edid",        "Toggle EDID emulator",           RCTRL, {K_F5}},
  {"wheel",       "Toggle mouse wheel switching",   RCTRL, {K_F6}},
  {"buzzer",      "Toggle buzzer",                  RCTRL, {K_F11}},
  {"rgb-off",     "Lighting off",                   RCTRL, {K_L, K_0}},
  {"rgb-follow",  "Lighting follows KVM indicators", RCTRL, {K_L, K_1}},
  {"rgb-marquee", "Lighting marquee",               RCTRL, {K_L, K_2}},
  {"rgb-breath",  "Lighting orange breathing",      RCTRL, {K_L, K_3}},
};

static const size_t ACTION_COUNT = sizeof(ACTIONS) / sizeof(ACTIONS[0]);

size_t actionCount() {
  return ACTION_COUNT;
}

const Action &actionAt(size_t index) {
  return ACTIONS[index];
}

const Action *findAction(const char *id) {
  for (size_t i = 0; i < ACTION_COUNT; i++) {
    if (strcmp(ACTIONS[i].id, id) == 0) return &ACTIONS[i];
  }
  return nullptr;
}

bool runAction(const Action &action) {
  size_t count = action.keys[1] ? 2 : (action.keys[0] ? 1 : 0);
  return typeSequence(action.modifier, action.keys, count);
}
