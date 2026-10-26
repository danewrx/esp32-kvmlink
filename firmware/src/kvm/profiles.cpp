#include "kvm/profiles.h"

#include <string.h>
#include "kvm/profiles/tesmart_dks202_m24.h"

// The first profile is the offline fallback. Other models are loaded from stored manifests.
static const KvmProfile *profiles[KVM_MAX_PROFILES] = {
  &TESMART_DKS202_M24,
};

static size_t profileCount = 1;
static size_t active = 0;
static uint32_t revision = 1;

static int indexOf(const char *id) {
  for (size_t i = 0; i < profileCount; i++) {
    if (strcmp(profiles[i]->id, id) == 0) return (int)i;
  }
  return -1;
}

size_t kvmProfileCount() {
  return profileCount;
}

const KvmProfile &kvmProfileAt(size_t index) {
  return *profiles[index];
}

const KvmProfile *kvmProfileById(const char *id) {
  int i = indexOf(id);
  return i < 0 ? nullptr : profiles[i];
}

const KvmProfile &kvmProfile() {
  return *profiles[active];
}

bool kvmSelectProfile(const char *id) {
  int i = indexOf(id);
  if (i < 0) return false;
  active = (size_t)i;
  revision++;
  return true;
}

bool kvmRegisterProfile(const KvmProfile *profile) {
  if (profileCount >= KVM_MAX_PROFILES || indexOf(profile->id) >= 0) return false;
  profiles[profileCount++] = profile;
  revision++;
  return true;
}

bool kvmUnregisterProfile(const char *id) {
  int i = indexOf(id);
  if (i <= 0) return false;
  for (size_t j = (size_t)i; j + 1 < profileCount; j++) profiles[j] = profiles[j + 1];
  profileCount--;
  if (active == (size_t)i) active = 0;
  else if (active > (size_t)i) active--;
  revision++;
  return true;
}

uint32_t kvmProfileRevision() {
  return revision;
}

void kvmProfileChanged() {
  revision++;
}

const char *kvmGroupLabel(const KvmProfile &profile, const char *groupId) {
  for (size_t i = 0; i < profile.groupCount; i++) {
    if (strcmp(profile.groups[i].id, groupId) == 0) return profile.groups[i].label;
  }
  return groupId;
}

bool kvmReplaceProfile(const KvmProfile *profile) {
  int i = indexOf(profile->id);
  if (i <= 0) return false;
  profiles[i] = profile;
  revision++;
  return true;
}
