#include "kvm/driver.h"

#include "kvm/hotkey.h"
#include "kvm/kvm_keyboard.h"
#include "kvm/profiles.h"

void kvmSetup() {
  switch (kvmProfile().control) {
    case KvmControl::UsbHotkeys:
      keyboardSetup();
      break;
  }
}

bool kvmReady() {
  switch (kvmProfile().control) {
    case KvmControl::UsbHotkeys:
      return keyboardMounted();
  }
  return false;
}

bool kvmRun(const Action &action) {
  return kvmRun(kvmProfile(), action);
}

bool kvmRun(const KvmProfile &profile, const Action &action) {
  switch (profile.control) {
    case KvmControl::UsbHotkeys: {
      uint8_t sequence[16];
      size_t count = kvmHotkeySequence(profile, action, sequence, sizeof(sequence));
      return typeKeys(sequence, count, profile.hotkeys.holdMs, profile.hotkeys.gapMs);
    }
  }
  return false;
}
