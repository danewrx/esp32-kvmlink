#pragma once

#include <stdint.h>
#include "core/validation.h"
#include "kvm/profile.h"

// Layouts of the account and API key records saved in flash. Every saved record starts with a version byte.
// To change a layout: add a new struct, bump RECORD_VERSION, keep the old struct below as a migration source,
// and extend the migrate functions. Records saved by older firmware are upgraded when they are loaded.

static const uint8_t USER_RECORD_VERSION = 1;
// Older firmware only understands administrators. Store operators with a version it skips.
static const uint8_t OPERATOR_RECORD_VERSION = 2;
static const uint8_t KEY_RECORD_VERSION = 2;

// Keys saved before they were tied to a KVM were all made for this one.
#define LEGACY_KEY_KVM "tesmart-dks202-m24"

static const size_t RECORD_SALT_LEN = 16;
static const size_t RECORD_HASH_LEN = 32;
static const size_t RECORD_KEY_ID_LEN = 8;
static const size_t RECORD_KEY_OWNER_LEN = 32;

struct UserRecord {
  uint8_t version;
  uint8_t reserved[3];
  char name[USER_NAME_MAX + 1];
  uint8_t role;
  uint32_t iterations;
  uint8_t salt[RECORD_SALT_LEN];
  uint8_t hash[RECORD_HASH_LEN];
};

struct KeyRecord {
  uint8_t version;
  uint8_t reserved[7];
  uint64_t scopes;
  uint32_t created;
  uint32_t expires;
  char id[RECORD_KEY_ID_LEN + 1];
  char name[KEY_NAME_MAX_BYTES + 1];
  char owner[RECORD_KEY_OWNER_LEN + 1];
  uint8_t hash[RECORD_HASH_LEN];
  char kvm[KVM_ID_MAX + 1];  // id of the KVM profile the key was made for
};

// Keys of version 1, before they were tied to a KVM.
struct KeyRecordV1 {
  uint8_t version;
  uint8_t reserved[7];
  uint64_t scopes;
  uint32_t created;
  uint32_t expires;
  char id[RECORD_KEY_ID_LEN + 1];
  char name[KEY_NAME_MAX_BYTES + 1];
  char owner[RECORD_KEY_OWNER_LEN + 1];
  uint8_t hash[RECORD_HASH_LEN];
};

// Before records had a version byte (firmware up to the web-client refactor). Told apart by their size.
struct UserRecordV0 {
  char name[USER_NAME_MAX + 1];
  uint8_t role;
  uint32_t iterations;
  uint8_t salt[RECORD_SALT_LEN];
  uint8_t hash[RECORD_HASH_LEN];
};

struct KeyRecordV0 {
  char id[RECORD_KEY_ID_LEN + 1];
  char name[KEY_NAME_MAX_BYTES + 1];
  char owner[RECORD_KEY_OWNER_LEN + 1];
  uint8_t hash[RECORD_HASH_LEN];
  uint32_t scopes;
  uint32_t created;
  uint32_t expires;
};

// The size is how a stored record is recognised, so a layout must never match another's.
static_assert(sizeof(UserRecordV0) == 88, "the stored layout of the old user record changed");
static_assert(sizeof(KeyRecordV0) == 152, "the stored layout of the old key record changed");
static_assert(sizeof(UserRecord) != sizeof(UserRecordV0), "user record versions must differ in size");
static_assert(sizeof(KeyRecordV1) == 168, "the stored layout of the version 1 key record changed");
static_assert(sizeof(KeyRecord) != sizeof(KeyRecordV0), "key record versions must differ in size");
static_assert(sizeof(KeyRecord) != sizeof(KeyRecordV1), "key record versions must differ in size");

UserRecord migrateUserRecord(const UserRecordV0 &old);
KeyRecord migrateKeyRecord(const KeyRecordV0 &old);
KeyRecord migrateKeyRecord(const KeyRecordV1 &old);
