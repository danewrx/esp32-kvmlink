#include "auth/scopes.h"

#include <string.h>
#include "core/json_util.h"
#include "kvm/profiles.h"

static const size_t NAME_LEN = 40;

// Rebuilt when the KVM in use, or its content, changes
static uint32_t builtRevision = 0;
static ScopeGroup groups[KVM_MAX_GROUPS];
static char groupNames[KVM_MAX_GROUPS][NAME_LEN];
static char actionNames[KVM_MAX_ACTIONS][NAME_LEN];
static uint64_t actionsAll = 0;

static void build() {
  const KvmProfile &profile = kvmProfile();
  if (builtRevision == kvmProfileRevision()) return;
  builtRevision = kvmProfileRevision();

  actionsAll = 0;
  for (size_t i = 0; i < profile.actionCount && i < KVM_MAX_ACTIONS; i++) {
    snprintf(actionNames[i], NAME_LEN, "actions:%s", profile.actions[i].id);
    actionsAll |= profile.actions[i].scope;
  }
  for (size_t g = 0; g < profile.groupCount && g < KVM_MAX_GROUPS; g++) {
    snprintf(groupNames[g], NAME_LEN, "actions:%s", profile.groups[g].id);
    groups[g].name = groupNames[g];
    groups[g].label = profile.groups[g].label;
    groups[g].mask = 0;
    for (size_t i = 0; i < profile.actionCount; i++) {
      if (strcmp(profile.actions[i].group, profile.groups[g].id) == 0) groups[g].mask |= profile.actions[i].scope;
    }
  }
}

uint64_t scopeActionsAll() {
  build();
  return actionsAll;
}

uint64_t scopeAll() {
  return scopeActionsAll() | SCOPE_LOG_READ;
}

uint64_t scopeActionsAll(const KvmProfile &profile) {
  uint64_t mask = 0;
  for (size_t i = 0; i < profile.actionCount; i++) mask |= profile.actions[i].scope;
  return mask;
}

uint64_t scopeAll(const KvmProfile &profile) {
  return scopeActionsAll(profile) | SCOPE_LOG_READ;
}

size_t scopeGroupCount() {
  build();
  return kvmProfile().groupCount;
}

const ScopeGroup &scopeGroup(size_t index) {
  build();
  return groups[index];
}

const char *scopeName(uint64_t bit) {
  build();
  if (bit == SCOPE_LOG_READ) return "log:read";
  const KvmProfile &profile = kvmProfile();
  for (size_t i = 0; i < profile.actionCount && i < KVM_MAX_ACTIONS; i++) {
    if (profile.actions[i].scope == bit) return actionNames[i];
  }
  return "";
}

void appendScopeNamesJson(String &out, uint64_t mask) {
  appendScopeNamesJson(kvmProfile(), out, mask);
}

void appendScopeNamesJson(const KvmProfile &profile, String &out, uint64_t mask) {
  bool first = true;
  for (uint64_t bit = 1; bit; bit <<= 1) {
    if (!(mask & bit)) continue;
    String name;
    if (bit == SCOPE_LOG_READ) name = "log:read";
    else {
      for (size_t i = 0; i < profile.actionCount; i++) {
        if (profile.actions[i].scope == bit) {
          name = String("actions:") + profile.actions[i].id;
          break;
        }
      }
    }
    if (!name.length()) continue;
    if (!first) out += ',';
    first = false;
    out += '"';
    appendJsonEscaped(out, name.c_str());
    out += '"';
  }
}

static bool scopeFromName(const KvmProfile &profile, const String &name, uint64_t &mask) {
  if (name == "actions") {
    mask |= scopeActionsAll(profile);
    return true;
  }
  if (name == "log:read") {
    mask |= SCOPE_LOG_READ;
    return true;
  }
  for (size_t g = 0; g < profile.groupCount; g++) {
    if (name == String("actions:") + profile.groups[g].id) {
      for (size_t i = 0; i < profile.actionCount; i++) {
        if (!strcmp(profile.actions[i].group, profile.groups[g].id)) mask |= profile.actions[i].scope;
      }
      return true;
    }
  }
  for (size_t i = 0; i < profile.actionCount; i++) {
    if (name == String("actions:") + profile.actions[i].id) {
      mask |= profile.actions[i].scope;
      return true;
    }
  }
  return false;
}

bool scopesFromNames(const String &list, uint64_t &mask, String &bad) {
  return scopesFromNames(kvmProfile(), list, mask, bad);
}

bool scopesFromNames(const KvmProfile &profile, const String &list, uint64_t &mask, String &bad) {
  mask = 0;
  bad = "";
  int start = 0;
  while (start <= (int)list.length()) {
    int comma = list.indexOf(',', start);
    if (comma < 0) comma = list.length();
    String name = list.substring(start, comma);
    name.trim();
    if (name.length() && !scopeFromName(profile, name, mask)) {
      bad = name;
      return false;
    }
    start = comma + 1;
  }
  return mask != 0;
}
