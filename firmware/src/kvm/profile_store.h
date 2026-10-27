#pragma once

#include <Arduino.h>
#include "kvm/profiles.h"
#include "kvm/version.h"

void kvmStoreLoad();
bool kvmStoreReady();
KvmVersion kvmStoredVersion(const char *id);
bool kvmStoreInstall(const char *json, size_t size, String &message);
bool kvmStoreCanRemove(const char *id, String &message);
bool kvmStoreRemove(const char *id, String &message);
void kvmStoreReset();
