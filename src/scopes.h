#pragma once

#include <stdint.h>
#include "actions.h"

enum Scope : uint32_t {
  SCOPE_ACTIONS_SWITCH_PC = 1u << 0,
  SCOPE_ACTIONS_MONITORS  = 1u << 1,
  SCOPE_ACTIONS_AUDIO_USB = 1u << 2,
  SCOPE_ACTIONS_LIGHTING  = 1u << 3,
  SCOPE_ACTIONS_SETTINGS  = 1u << 4,
  SCOPE_LOG_READ          = 1u << 5,
};

static const uint32_t SCOPE_ACTIONS_ALL = SCOPE_ACTIONS_SWITCH_PC | SCOPE_ACTIONS_MONITORS |
                                          SCOPE_ACTIONS_AUDIO_USB | SCOPE_ACTIONS_LIGHTING | SCOPE_ACTIONS_SETTINGS;
static const uint32_t SCOPE_ALL = SCOPE_ACTIONS_ALL | SCOPE_LOG_READ;

// 0 if action group has no scope, admin only
uint32_t scopeForAction(const Action &action);

const char *scopeName(uint32_t scope);
