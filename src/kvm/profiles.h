#pragma once

#include "kvm/profile.h"

// Every KVM this firmware can control, and the one in use.
size_t kvmProfileCount();
const KvmProfile &kvmProfileAt(size_t index);

// Returns nullptr if no profile has this id.
const KvmProfile *kvmProfileById(const char *id);

// The KVM in use.
const KvmProfile &kvmProfile();

// Switches the KVM in use. Returns false if no profile has this id.
bool kvmSelectProfile(const char *id);
