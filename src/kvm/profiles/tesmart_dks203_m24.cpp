#include "kvm/profiles/tesmart_dks203_m24.h"

#include "kvm/hid_keys.h"

// Hotkeys from the TESmart DKS203-M24 manual, section 10.3. Same as the DKS202-M24, with three monitors.
static const KvmGroup GROUPS[] = {
  {"switch-pc", "Switch PC"},
  {"monitors",  "Monitors"},
  {"audio-usb", "Audio and USB"},
  {"lighting",  "Lighting"},
  {"settings",  "KVM settings"},
};

static const Action ACTIONS[] = {
  {"pc1", "Select PC 1", "switch-pc", HID_RCTRL, {HID_1}, KVM_SCOPE(0)},
  {"pc2", "Select PC 2", "switch-pc", HID_RCTRL, {HID_2}, KVM_SCOPE(1)},
  {"prev", "Previous input port", "switch-pc", HID_RCTRL, {HID_PGUP}, KVM_SCOPE(2)},
  {"next", "Next input port", "switch-pc", HID_RCTRL, {HID_PGDN}, KVM_SCOPE(3)},
  {"mon1", "Keyboard/mouse to monitor 1", "monitors", HID_RCTRL, {HID_LEFT}, KVM_SCOPE(4)},
  {"mon2", "Keyboard/mouse to monitor 2", "monitors", HID_RCTRL, {HID_DOWN}, KVM_SCOPE(5)},
  {"mon3", "Keyboard/mouse to monitor 3", "monitors", HID_RCTRL, {HID_RIGHT}, KVM_SCOPE(19)},
  {"focus", "Switch keyboard/mouse focus", "monitors", HID_RALT, {}, KVM_SCOPE(6)},
  {"follow", "Toggle follow mode", "audio-usb", HID_RCTRL, {HID_TILDE}, KVM_SCOPE(7)},
  {"usb-audio", "Switch USB/audio channel", "audio-usb", HID_RCTRL, {HID_0}, KVM_SCOPE(8)},
  {"km-mode", "Toggle keyboard/mouse mode", "settings", HID_RCTRL, {HID_F2}, KVM_SCOPE(9), "Changing keyboard/mouse mode can need a KVM restart to settle. Continue?"},
  {"network", "Toggle built-in network card", "settings", HID_RCTRL, {HID_F4}, KVM_SCOPE(10), "This can drop the network on connected PCs. Continue?"},
  {"edid", "Toggle EDID emulator", "settings", HID_RCTRL, {HID_F5}, KVM_SCOPE(11), "Your screens may flicker or change resolution. Continue?"},
  {"wheel", "Toggle mouse wheel switching", "settings", HID_RCTRL, {HID_F6}, KVM_SCOPE(12)},
  {"buzzer", "Toggle buzzer", "settings", HID_RCTRL, {HID_F11}, KVM_SCOPE(13)},
  {"rgb-off", "Lighting off", "lighting", HID_RCTRL, {HID_L, HID_0}, KVM_SCOPE(14)},
  {"rgb-follow", "Lighting follows KVM indicators", "lighting", HID_RCTRL, {HID_L, HID_1}, KVM_SCOPE(15)},
  {"rgb-marquee", "Lighting marquee", "lighting", HID_RCTRL, {HID_L, HID_2}, KVM_SCOPE(16)},
  {"rgb-breath", "Lighting orange breathing", "lighting", HID_RCTRL, {HID_L, HID_3}, KVM_SCOPE(17)},
};

const KvmProfile TESMART_DKS203_M24 = {
  "tesmart-dks203-m24",
  "TESmart DKS203-M24",
  KvmControl::UsbHotkeys,
  {2, 50, 80},
  GROUPS,
  sizeof(GROUPS) / sizeof(GROUPS[0]),
  ACTIONS,
  sizeof(ACTIONS) / sizeof(ACTIONS[0]),
  "TESmart",
  "DKS203-M24",
  "/assets/images/kvm/tesmart/dks203-m24.jpg",
  "/assets/images/brands/tesmart.png",
};
