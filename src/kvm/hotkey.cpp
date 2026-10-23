#include "kvm/hotkey.h"

size_t kvmHotkeySequence(const KvmProfile &profile, const Action &action, uint8_t *out, size_t max) {
  size_t count = 0;
  for (uint8_t i = 0; i < profile.hotkeys.prefixTaps && count < max; i++) out[count++] = action.prefix;
  for (size_t i = 0; i < KVM_MAX_KEYS && action.keys[i] && count < max; i++) out[count++] = action.keys[i];
  return count;
}
