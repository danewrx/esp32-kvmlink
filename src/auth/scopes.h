#pragma once

#include <Arduino.h>
#include "kvm/actions.h"

// One bit per action, in a 64-bit mask. Bits are permanent: stored API keys depend on them, so never
// renumber or reuse one. New actions take the next free bit.
enum Scope : uint64_t {
  SCOPE_PC1          = 1ull << 0,
  SCOPE_PC2          = 1ull << 1,
  SCOPE_PREV         = 1ull << 2,
  SCOPE_NEXT         = 1ull << 3,
  SCOPE_MON1         = 1ull << 4,
  SCOPE_MON2         = 1ull << 5,
  SCOPE_FOCUS        = 1ull << 6,
  SCOPE_FOLLOW       = 1ull << 7,
  SCOPE_USB_AUDIO    = 1ull << 8,
  SCOPE_KM_MODE      = 1ull << 9,
  SCOPE_NETWORK      = 1ull << 10,
  SCOPE_EDID         = 1ull << 11,
  SCOPE_WHEEL        = 1ull << 12,
  SCOPE_BUZZER       = 1ull << 13,
  SCOPE_RGB_OFF      = 1ull << 14,
  SCOPE_RGB_FOLLOW   = 1ull << 15,
  SCOPE_RGB_MARQUEE  = 1ull << 16,
  SCOPE_RGB_BREATH   = 1ull << 17,
  SCOPE_LOG_READ     = 1ull << 18,
};

static const uint64_t SCOPES_SWITCH_PC = SCOPE_PC1 | SCOPE_PC2 | SCOPE_PREV | SCOPE_NEXT;
static const uint64_t SCOPES_MONITORS  = SCOPE_MON1 | SCOPE_MON2 | SCOPE_FOCUS;
static const uint64_t SCOPES_AUDIO_USB = SCOPE_FOLLOW | SCOPE_USB_AUDIO;
static const uint64_t SCOPES_SETTINGS  = SCOPE_KM_MODE | SCOPE_NETWORK | SCOPE_EDID | SCOPE_WHEEL | SCOPE_BUZZER;
static const uint64_t SCOPES_LIGHTING  = SCOPE_RGB_OFF | SCOPE_RGB_FOLLOW | SCOPE_RGB_MARQUEE | SCOPE_RGB_BREATH;
static const uint64_t SCOPES_ACTIONS_ALL = SCOPES_SWITCH_PC | SCOPES_MONITORS | SCOPES_AUDIO_USB | SCOPES_SETTINGS | SCOPES_LIGHTING;
static const uint64_t SCOPE_ALL = SCOPES_ACTIONS_ALL | SCOPE_LOG_READ;

// 0 for an action with no scope, which only an admin session can then run.
uint64_t scopeForAction(const Action &action);

struct ScopeGroup {
  const char *name;
  const char *label;
  uint64_t mask;
};

size_t scopeGroupCount();
const ScopeGroup &scopeGroup(size_t index);

// Name of a single scope bit
const char *scopeName(uint64_t bit);

// Appends names of every scope in `mask` as a JSON array body
void appendScopeNamesJson(String &out, uint64_t mask);

// Parses a comma-separated list of scope names
bool scopesFromNames(const String &list, uint64_t &mask, String &bad);
