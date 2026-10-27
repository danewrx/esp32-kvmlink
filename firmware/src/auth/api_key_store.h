#pragma once

#include <Arduino.h>
#include "core/validation.h"
#include "kvm/profile.h"

static const size_t MAX_API_KEYS = 16;
static const uint32_t MAX_KEY_EXPIRY_DAYS = 3650;

#ifndef API_KEY_DAY_SECONDS
#define API_KEY_DAY_SECONDS 86400UL
#endif

struct ApiKeyInfo {
  char id[9];
  char name[65];   // 32 characters max, stored as UTF-8
  char owner[33];
  char kvm[KVM_ID_MAX + 1];  // id of the KVM profile the key was made for
  uint64_t scopes;
  uint32_t created;   // 0 if the clock was not set at the time
  uint32_t expires;   // 0 = never
  uint32_t lastUsed;  // 0 = not since boot
};

enum class KeyCreate { Ok, Invalid, Full, ClockNotSet, SaveFailed };

void apiKeyStoreLoad();

// On success `keyOut` holds the full key (kvm_<id>_<secret>)
KeyCreate apiKeyCreate(const KvmProfile &profile, const String &name, const String &owner, uint64_t scopes, uint32_t expiresInDays,
                       String &keyOut, ApiKeyInfo &info);

// Checks the key expiry (which needs a set clock) and records
bool apiKeyVerify(const String &presented, ApiKeyInfo &info);

size_t apiKeyCount();
bool apiKeyAt(size_t index, ApiKeyInfo &info);
bool apiKeyRevoke(const String &id);
bool apiKeyRevokeForKvm(const char *id);
void apiKeyStoreReset();
