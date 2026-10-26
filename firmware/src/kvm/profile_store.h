#pragma once

#include <Arduino.h>
#include "kvm/profiles.h"

void kvmStoreLoad();
bool kvmStoreReady();
uint32_t kvmStoredVersion(const char *id);
bool kvmStoreInstall(const char *json, size_t size, String &message);
bool kvmStoreRemove(const char *id, String &message);
void kvmStoreReset();
