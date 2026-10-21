#include "scopes.h"

#include <string.h>

struct GroupScope {
  const char *group;
  uint32_t scope;
};

static const GroupScope GROUP_SCOPES[] = {
  {"Switch PC",     SCOPE_ACTIONS_SWITCH_PC},
  {"Monitors",      SCOPE_ACTIONS_MONITORS},
  {"Audio and USB", SCOPE_ACTIONS_AUDIO_USB},
  {"Lighting",      SCOPE_ACTIONS_LIGHTING},
  {"KVM settings",  SCOPE_ACTIONS_SETTINGS},
};

uint32_t scopeForAction(const Action &action) {
  for (const GroupScope &g : GROUP_SCOPES) {
    if (strcmp(g.group, action.group) == 0) return g.scope;
  }
  return 0;
}

const char *scopeName(uint32_t scope) {
  switch (scope) {
    case SCOPE_ACTIONS_SWITCH_PC: return "actions:switch-pc";
    case SCOPE_ACTIONS_MONITORS:  return "actions:monitors";
    case SCOPE_ACTIONS_AUDIO_USB: return "actions:audio-usb";
    case SCOPE_ACTIONS_LIGHTING:  return "actions:lighting";
    case SCOPE_ACTIONS_SETTINGS:  return "actions:settings";
    case SCOPE_LOG_READ:          return "log:read";
    default:                      return "";
  }
}
