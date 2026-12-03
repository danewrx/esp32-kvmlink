#include "kvm/actions.h"

#include <string.h>
#include "kvm/profiles.h"

size_t actionCount() {
  return kvmProfile().actionCount;
}

const Action &actionAt(size_t index) {
  return kvmProfile().actions[index];
}

const Action *findAction(const char *id) {
  return findAction(kvmProfile(), id);
}

const Action *findAction(const KvmProfile &profile, const char *id) {
  for (size_t i = 0; i < profile.actionCount; i++) {
    if (strcmp(profile.actions[i].id, id) == 0) return &profile.actions[i];
  }
  return nullptr;
}

const char *actionGroupLabel(const Action &action) {
  return kvmGroupLabel(kvmProfile(), action.group);
}
