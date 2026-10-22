#pragma once

#include <Arduino.h>
#include "kvm/actions.h"

// One bit per action. Bits are permanent: stored API keys depend on them, so never
// renumber or reuse one. New actions take the next free bit.
enum Scope : uint32_t {
  SCOPE_PC1          = 1u << 0,
  SCOPE_PC2          = 1u << 1,
  SCOPE_PREV         = 1u << 2,
  SCOPE_NEXT         = 1u << 3,
  SCOPE_MON1         = 1u << 4,
  SCOPE_MON2         = 1u << 5,
  SCOPE_FOCUS        = 1u << 6,
  SCOPE_FOLLOW       = 1u << 7,
  SCOPE_USB_AUDIO    = 1u << 8,
  SCOPE_KM_MODE      = 1u << 9,
  SCOPE_NETWORK      = 1u << 10,
  SCOPE_EDID         = 1u << 11,
  SCOPE_WHEEL        = 1u << 12,
  SCOPE_BUZZER       = 1u << 13,
  SCOPE_RGB_OFF      = 1u << 14,
  SCOPE_RGB_FOLLOW   = 1u << 15,
  SCOPE_RGB_MARQUEE  = 1u << 16,
  SCOPE_RGB_BREATH   = 1u << 17,
  SCOPE_LOG_READ     = 1u << 18,
};

static const uint32_t SCOPES_SWITCH_PC = SCOPE_PC1 | SCOPE_PC2 | SCOPE_PREV | SCOPE_NEXT;
static const uint32_t SCOPES_MONITORS  = SCOPE_MON1 | SCOPE_MON2 | SCOPE_FOCUS;
static const uint32_t SCOPES_AUDIO_USB = SCOPE_FOLLOW | SCOPE_USB_AUDIO;
static const uint32_t SCOPES_SETTINGS  = SCOPE_KM_MODE | SCOPE_NETWORK | SCOPE_EDID | SCOPE_WHEEL | SCOPE_BUZZER;
static const uint32_t SCOPES_LIGHTING  = SCOPE_RGB_OFF | SCOPE_RGB_FOLLOW | SCOPE_RGB_MARQUEE | SCOPE_RGB_BREATH;
static const uint32_t SCOPES_ACTIONS_ALL = SCOPES_SWITCH_PC | SCOPES_MONITORS | SCOPES_AUDIO_USB | SCOPES_SETTINGS | SCOPES_LIGHTING;
static const uint32_t SCOPE_ALL = SCOPES_ACTIONS_ALL | SCOPE_LOG_READ;

// 0 for an action with no scope, which only an admin session can then run.
uint32_t scopeForAction(const Action &action);

struct ScopeGroup {
  const char *name;
  const char *label;
  uint32_t mask;
};

size_t scopeGroupCount();
const ScopeGroup &scopeGroup(size_t index);

// Name of a single scope bit
const char *scopeName(uint32_t bit);

// Appends names of every scope in `mask` as a JSON array body
void appendScopeNamesJson(String &out, uint32_t mask);

// Parses a comma-separated list of scope names
bool scopesFromNames(const String &list, uint32_t &mask, String &bad);
