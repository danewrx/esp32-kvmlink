#pragma once

#include <stdint.h>
#include "kvm/profile.h"

// Every KVM this firmware can control, and the one in use. The built-in profiles are listed in profiles.cpp.
static const size_t KVM_MAX_PROFILES = 8;

size_t kvmProfileCount();
const KvmProfile &kvmProfileAt(size_t index);

// Returns nullptr if no profile has this id.
const KvmProfile *kvmProfileById(const char *id);

// The KVM in use.
const KvmProfile &kvmProfile();

// Switches the KVM in use. Returns false if no profile has this id.
bool kvmSelectProfile(const char *id);

// Adds a profile. Returns false if the list is full or a profile already has this id.
bool kvmRegisterProfile(const KvmProfile *profile);

// Counts every change to the list, the selection, or (when reported with kvmProfileChanged) a profile's content,
// so things built from the profile in use know when to rebuild.
uint32_t kvmProfileRevision();

// Call after editing a registered profile's groups or actions.
void kvmProfileChanged();

// Removes a profile. If it was in use, the default one (the first) takes over. The first one cannot be removed.
bool kvmUnregisterProfile(const char *id);
