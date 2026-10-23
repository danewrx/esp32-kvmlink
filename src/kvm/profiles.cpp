#include "kvm/profiles.h"

#include <string.h>
#include "kvm/profiles/tesmart_dks202_m24.h"

// The first profile is the default. A new KVM adds its profile here.
static const KvmProfile *const PROFILES[] = {
  &TESMART_DKS202_M24,
};

static const size_t PROFILE_COUNT = sizeof(PROFILES) / sizeof(PROFILES[0]);

static size_t active = 0;

size_t kvmProfileCount() {
  return PROFILE_COUNT;
}

const KvmProfile &kvmProfileAt(size_t index) {
  return *PROFILES[index];
}

const KvmProfile *kvmProfileById(const char *id) {
  for (size_t i = 0; i < PROFILE_COUNT; i++) {
    if (strcmp(PROFILES[i]->id, id) == 0) return PROFILES[i];
  }
  return nullptr;
}

const KvmProfile &kvmProfile() {
  return *PROFILES[active];
}

bool kvmSelectProfile(const char *id) {
  for (size_t i = 0; i < PROFILE_COUNT; i++) {
    if (strcmp(PROFILES[i]->id, id) == 0) {
      active = i;
      return true;
    }
  }
  return false;
}

const char *kvmGroupLabel(const KvmProfile &profile, const char *groupId) {
  for (size_t i = 0; i < profile.groupCount; i++) {
    if (strcmp(profile.groups[i].id, groupId) == 0) return profile.groups[i].label;
  }
  return groupId;
}
