#pragma once

#include <ArduinoJson.h>
#include "kvm/profile.h"
#include "kvm/version.h"

static const size_t KVM_MANIFEST_MAX_BYTES = 24576;
static const uint32_t KVM_MANIFEST_SCHEMA = 1;

// Strings in the profile point into its document. Keep this owner alive while registered.
class KvmManifest {
 public:
  KvmManifest() = default;
  KvmManifest(const KvmManifest &) = delete;
  KvmManifest &operator=(const KvmManifest &) = delete;
  bool parse(const char *json, size_t size, const char *&error);
  const KvmProfile &profile() const { return value; }
  KvmVersion version() const { return profileVersion; }
  bool compatibleWith(const KvmProfile &previous, const char *&error) const;

 private:
  JsonDocument document;
  KvmProfile value = {};
  KvmGroup groups[KVM_MAX_GROUPS] = {};
  Action actions[KVM_MAX_ACTIONS] = {};
  KvmVersion profileVersion = 0;
  char versionText[24] = {};
};
