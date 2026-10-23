#include "auth/records.h"

#include <string.h>

UserRecord migrateUserRecord(const UserRecordV0 &old) {
  UserRecord next;
  memset(&next, 0, sizeof(next));
  next.version = USER_RECORD_VERSION;
  memcpy(next.name, old.name, sizeof(next.name));
  next.role = old.role;
  next.iterations = old.iterations;
  memcpy(next.salt, old.salt, sizeof(next.salt));
  memcpy(next.hash, old.hash, sizeof(next.hash));
  return next;
}

KeyRecord migrateKeyRecord(const KeyRecordV0 &old) {
  KeyRecord next;
  memset(&next, 0, sizeof(next));
  next.version = KEY_RECORD_VERSION;
  strcpy(next.kvm, LEGACY_KEY_KVM);
  next.scopes = old.scopes;
  next.created = old.created;
  next.expires = old.expires;
  memcpy(next.id, old.id, sizeof(next.id));
  memcpy(next.name, old.name, sizeof(next.name));
  memcpy(next.owner, old.owner, sizeof(next.owner));
  memcpy(next.hash, old.hash, sizeof(next.hash));
  return next;
}

KeyRecord migrateKeyRecord(const KeyRecordV1 &old) {
  KeyRecord next;
  memset(&next, 0, sizeof(next));
  next.version = KEY_RECORD_VERSION;
  strcpy(next.kvm, LEGACY_KEY_KVM);
  next.scopes = old.scopes;
  next.created = old.created;
  next.expires = old.expires;
  memcpy(next.id, old.id, sizeof(next.id));
  memcpy(next.name, old.name, sizeof(next.name));
  memcpy(next.owner, old.owner, sizeof(next.owner));
  memcpy(next.hash, old.hash, sizeof(next.hash));
  return next;
}
