#include "auth/scopes.h"

#include <string.h>
#include "core/json_util.h"

struct ActionScope {
  const char *id;
  uint32_t bit;
};

static const ActionScope ACTION_SCOPES[] = {
  {"pc1", SCOPE_PC1},           {"pc2", SCOPE_PC2},
  {"prev", SCOPE_PREV},         {"next", SCOPE_NEXT},
  {"mon1", SCOPE_MON1},         {"mon2", SCOPE_MON2},
  {"focus", SCOPE_FOCUS},       {"follow", SCOPE_FOLLOW},
  {"usb-audio", SCOPE_USB_AUDIO},
  {"km-mode", SCOPE_KM_MODE},   {"network", SCOPE_NETWORK},
  {"edid", SCOPE_EDID},         {"wheel", SCOPE_WHEEL},
  {"buzzer", SCOPE_BUZZER},
  {"rgb-off", SCOPE_RGB_OFF},   {"rgb-follow", SCOPE_RGB_FOLLOW},
  {"rgb-marquee", SCOPE_RGB_MARQUEE}, {"rgb-breath", SCOPE_RGB_BREATH},
};

static const ScopeGroup GROUPS[] = {
  {"actions:switch-pc", "Switch PC",     SCOPES_SWITCH_PC},
  {"actions:monitors",  "Monitors",      SCOPES_MONITORS},
  {"actions:audio-usb", "Audio and USB", SCOPES_AUDIO_USB},
  {"actions:lighting",  "Lighting",      SCOPES_LIGHTING},
  {"actions:settings",  "KVM settings",  SCOPES_SETTINGS},
};

uint32_t scopeForAction(const Action &action) {
  for (const ActionScope &s : ACTION_SCOPES) {
    if (strcmp(s.id, action.id) == 0) return s.bit;
  }
  return 0;
}

size_t scopeGroupCount() {
  return sizeof(GROUPS) / sizeof(GROUPS[0]);
}

const ScopeGroup &scopeGroup(size_t index) {
  return GROUPS[index];
}

const char *scopeName(uint32_t bit) {
  static char names[sizeof(ACTION_SCOPES) / sizeof(ACTION_SCOPES[0])][24];
  if (bit == SCOPE_LOG_READ) return "log:read";
  for (size_t i = 0; i < sizeof(ACTION_SCOPES) / sizeof(ACTION_SCOPES[0]); i++) {
    if (ACTION_SCOPES[i].bit != bit) continue;
    snprintf(names[i], sizeof(names[i]), "actions:%s", ACTION_SCOPES[i].id);
    return names[i];
  }
  return "";
}

void appendScopeNamesJson(String &out, uint32_t mask) {
  bool first = true;
  for (uint32_t bit = 1; bit && bit <= SCOPE_LOG_READ; bit <<= 1) {
    if (!(mask & bit)) continue;
    const char *name = scopeName(bit);
    if (!name[0]) continue;
    if (!first) out += ',';
    first = false;
    out += '"';
    appendJsonEscaped(out, name);
    out += '"';
  }
}

static bool scopeFromName(const String &name, uint32_t &mask) {
  if (name == "actions") {
    mask |= SCOPES_ACTIONS_ALL;
    return true;
  }
  if (name == "log:read") {
    mask |= SCOPE_LOG_READ;
    return true;
  }
  for (const ScopeGroup &g : GROUPS) {
    if (name == g.name) {
      mask |= g.mask;
      return true;
    }
  }
  for (const ActionScope &s : ACTION_SCOPES) {
    if (name == String("actions:") + s.id) {
      mask |= s.bit;
      return true;
    }
  }
  return false;
}

bool scopesFromNames(const String &list, uint32_t &mask, String &bad) {
  mask = 0;
  int start = 0;
  while (start <= (int)list.length()) {
    int comma = list.indexOf(',', start);
    if (comma < 0) comma = list.length();
    String name = list.substring(start, comma);
    name.trim();
    if (name.length() && !scopeFromName(name, mask)) {
      bad = name;
      return false;
    }
    start = comma + 1;
  }
  return mask != 0;
}
