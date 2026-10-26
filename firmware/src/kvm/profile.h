#pragma once

#include <stddef.h>
#include <stdint.h>

// Profiles describe KVM hotkeys and actions. Downloaded models live in catalog/; the firmware keeps one fallback.

// An action's scope is one bit of an API key's permissions. Bits are permanent: stored keys depend on them,
// so never renumber or reuse one within a profile. Bit 18 is reserved for the "read the log" scope.
#define KVM_SCOPE(bit) (1ull << (bit))

static const size_t KVM_ID_MAX = 40;  // longest profile id; it is saved with settings and API keys
static const size_t KVM_MAX_KEYS = 4;
static const size_t KVM_MAX_GROUPS = 16;
static const size_t KVM_MAX_ACTIONS = 62;  // bits 0..63, minus the reserved log bit and one spare

// A named section of actions, shown as a heading and usable as a single scope ("actions:<id>")
struct KvmGroup {
  const char *id;     // stable, lowercase with dashes
  const char *label;  // human-readable, UTF-8
};

// One thing the KVM can be told to do
struct Action {
  const char *id;       // stable API id; desktop scripts and API keys depend on these
  const char *label;    // human-readable, UTF-8
  const char *group;    // id of a KvmGroup
  uint8_t prefix;       // HID usage tapped first (see kvm/hid_keys.h)
  uint8_t keys[KVM_MAX_KEYS];  // HID usages typed after the prefix; 0 = unused
  uint64_t scope;       // one bit, see KVM_SCOPE
  const char *confirm;  // dashboard warning shown before running; nullptr = none
};

enum class KvmControl : uint8_t {
  UsbHotkeys,  // typed as keyboard hotkeys through the keyboard port
};

// How a hotkey is typed: the prefix is tapped `prefixTaps` times, then each key once
struct HotkeyStyle {
  uint8_t prefixTaps;
  uint16_t holdMs;  // how long each key is held down
  uint16_t gapMs;   // pause after each key
};

struct KvmProfile {
  const char *id;    // stable; saved with settings. Lowercase letters, digits and dashes.
  const char *name;  // shown to people
  KvmControl control;
  HotkeyStyle hotkeys;
  const KvmGroup *groups;
  size_t groupCount;
  const Action *actions;
  size_t actionCount;
  const char *brand;
  const char *model;
  const char *image;
  const char *brandLogo;
  const char *author;
  const char *description;
  const char *version;
};

// Label of the group with this id, or the id itself when there is no such group
const char *kvmGroupLabel(const KvmProfile &profile, const char *groupId);
