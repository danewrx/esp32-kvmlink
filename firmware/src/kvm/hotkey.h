#pragma once

#include "kvm/profile.h"

// The keys to tap, in order, to run an action: the prefix `prefixTaps` times, then each of its keys.
// Returns how many were written to `out` (at most `max`).
size_t kvmHotkeySequence(const KvmProfile &profile, const Action &action, uint8_t *out, size_t max);
