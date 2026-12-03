#pragma once

#include <stddef.h>
#include "kvm/profile.h"

// The actions of the KVM in use (see kvm/profiles.h).
size_t actionCount();
const Action &actionAt(size_t index);

// Returns nullptr if `id` is not one of them.
const Action *findAction(const char *id);
const Action *findAction(const KvmProfile &profile, const char *id);

// Label of the section an action belongs to.
const char *actionGroupLabel(const Action &action);
