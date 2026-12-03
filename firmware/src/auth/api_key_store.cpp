#include "auth/api_key_store.h"

#include <Preferences.h>
#include "auth/records.h"
#include "core/clock_util.h"
#include "core/crypto_util.h"
#include "auth/scopes.h"
#include "kvm/profiles.h"

static const char *NAMESPACE = "kvm_keys";
static const size_t ID_HEX = RECORD_KEY_ID_LEN;
static const size_t SECRET_BYTES = 32;
static const char PREFIX[] = "kvm_";

static KeyRecord records[MAX_API_KEYS];
static bool used[MAX_API_KEYS];
static uint32_t lastUsed[MAX_API_KEYS];

static String slotKey(size_t index) {
  return "k" + String(index);
}

static bool saveSlot(size_t index);

void apiKeyStoreLoad() {
  memset(used, 0, sizeof(used));
  memset(lastUsed, 0, sizeof(lastUsed));
  bool upgraded[MAX_API_KEYS] = {};
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, true)) return;
  for (size_t i = 0; i < MAX_API_KEYS; i++) {
    String key = slotKey(i);
    if (!prefs.isKey(key.c_str())) continue;
    size_t length = prefs.getBytesLength(key.c_str());
    if (length == sizeof(KeyRecord)) {
      prefs.getBytes(key.c_str(), &records[i], sizeof(KeyRecord));
      used[i] = records[i].version == KEY_RECORD_VERSION;
      if (!used[i]) Serial.printf("Keys: slot %u has record version %u, which this firmware cannot read\n", (unsigned)i, records[i].version);
    } else if (length == sizeof(KeyRecordV1)) {
      KeyRecordV1 old;
      prefs.getBytes(key.c_str(), &old, sizeof(old));
      records[i] = migrateKeyRecord(old);
      used[i] = upgraded[i] = true;
    } else if (length == sizeof(KeyRecordV0)) {
      KeyRecordV0 old;
      prefs.getBytes(key.c_str(), &old, sizeof(old));
      records[i] = migrateKeyRecord(old);
      used[i] = upgraded[i] = true;
    } else {
      Serial.printf("Keys: slot %u has an unreadable record (%u bytes)\n", (unsigned)i, (unsigned)length);
    }
  }
  prefs.end();

  for (size_t i = 0; i < MAX_API_KEYS; i++) {
    if (upgraded[i] && saveSlot(i)) Serial.printf("Keys: upgraded slot %u to record version %u\n", (unsigned)i, KEY_RECORD_VERSION);
  }
}

static bool saveSlot(size_t index) {
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) return false;
  bool ok = prefs.putBytes(slotKey(index).c_str(), &records[index], sizeof(KeyRecord)) == sizeof(KeyRecord);
  prefs.end();
  return ok;
}

static void fill(size_t slot, ApiKeyInfo &info) {
  const KeyRecord &r = records[slot];
  strlcpy(info.id, r.id, sizeof(info.id));
  strlcpy(info.name, r.name, sizeof(info.name));
  strlcpy(info.owner, r.owner, sizeof(info.owner));
  strlcpy(info.kvm, r.kvm, sizeof(info.kvm));
  info.scopes = r.scopes;
  info.created = r.created;
  info.expires = r.expires;
  info.lastUsed = lastUsed[slot];
}

static int findById(const char *id) {
  for (size_t i = 0; i < MAX_API_KEYS; i++) {
    if (used[i] && strcmp(records[i].id, id) == 0) return i;
  }
  return -1;
}

KeyCreate apiKeyCreate(const KvmProfile &profile, const String &name, const String &owner, uint64_t scopes, uint32_t expiresInDays,
                       String &keyOut, ApiKeyInfo &info) {
  if (!apiKeyNameValid(name) || scopes == 0 || (scopes & ~scopeAll(profile)) || expiresInDays > MAX_KEY_EXPIRY_DAYS) {
    return KeyCreate::Invalid;
  }
  time_t now = clockNow();
  if (expiresInDays > 0 && now == 0) return KeyCreate::ClockNotSet;

  int slot = -1;
  for (size_t i = 0; i < MAX_API_KEYS && slot < 0; i++) {
    if (!used[i]) slot = i;
  }
  if (slot < 0) return KeyCreate::Full;

  KeyRecord rec = {};
  rec.version = KEY_RECORD_VERSION;
  strlcpy(rec.kvm, profile.id, sizeof(rec.kvm));
  uint8_t raw[SECRET_BYTES];
  do {
    uint8_t idBytes[ID_HEX / 2];
    randomBytes(idBytes, sizeof(idBytes));
    strlcpy(rec.id, toHex(idBytes, sizeof(idBytes)).c_str(), sizeof(rec.id));
  } while (findById(rec.id) >= 0);

  randomBytes(raw, sizeof(raw));
  String secret = toHex(raw, sizeof(raw));
  sha256((const uint8_t *)secret.c_str(), secret.length(), rec.hash);

  strlcpy(rec.name, name.c_str(), sizeof(rec.name));
  strlcpy(rec.owner, owner.c_str(), sizeof(rec.owner));
  rec.scopes = scopes;
  rec.created = now;
  rec.expires = expiresInDays ? now + expiresInDays * API_KEY_DAY_SECONDS : 0;

  records[slot] = rec;
  if (!saveSlot(slot)) return KeyCreate::SaveFailed;
  used[slot] = true;
  lastUsed[slot] = 0;

  keyOut = String(PREFIX) + rec.id + "_" + secret;
  fill(slot, info);
  return KeyCreate::Ok;
}

bool apiKeyVerify(const String &presented, ApiKeyInfo &info) {
  const size_t prefixLen = sizeof(PREFIX) - 1;
  const size_t expected = prefixLen + ID_HEX + 1 + SECRET_BYTES * 2;
  if (presented.length() != expected || !presented.startsWith(PREFIX) || presented[prefixLen + ID_HEX] != '_') return false;

  String id = presented.substring(prefixLen, prefixLen + ID_HEX);
  String secret = presented.substring(prefixLen + ID_HEX + 1);

  uint8_t hash[SHA256_LEN];
  sha256((const uint8_t *)secret.c_str(), secret.length(), hash);

  int slot = findById(id.c_str());
  static const uint8_t none[SHA256_LEN] = {};
  bool match = constantTimeEqual(hash, slot >= 0 ? records[slot].hash : none, SHA256_LEN);
  if (slot < 0 || !match) return false;

  if (records[slot].expires) {
    time_t now = clockNow();
    if (now == 0 || (uint32_t)now >= records[slot].expires) return false;
  }

  if (!kvmProfileById(records[slot].kvm)) return false;

  time_t now = clockNow();
  lastUsed[slot] = now ? (uint32_t)now : 0;
  fill(slot, info);
  return true;
}

size_t apiKeyCount() {
  size_t n = 0;
  for (size_t i = 0; i < MAX_API_KEYS; i++) n += used[i];
  return n;
}

bool apiKeyAt(size_t index, ApiKeyInfo &info) {
  for (size_t i = 0, seen = 0; i < MAX_API_KEYS; i++) {
    if (!used[i]) continue;
    if (seen++ == index) {
      fill(i, info);
      return true;
    }
  }
  return false;
}

bool apiKeyRevoke(const String &id) {
  int slot = findById(id.c_str());
  if (slot < 0) return false;

  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) return false;
  bool removed = prefs.remove(slotKey(slot).c_str());
  prefs.end();
  if (!removed) return false;
  used[slot] = false;
  lastUsed[slot] = 0;
  memset(&records[slot], 0, sizeof(KeyRecord));
  return true;
}

bool apiKeyRevokeForKvm(const char *id) {
  for (size_t i = 0; i < MAX_API_KEYS; i++) {
    if (used[i] && !strcmp(records[i].kvm, id) && !apiKeyRevoke(records[i].id)) return false;
  }
  return true;
}

void apiKeyStoreReset() {
  Preferences prefs;
  if (prefs.begin(NAMESPACE, false)) {
    prefs.clear();
    prefs.end();
  }
  memset(used, 0, sizeof(used));
  memset(lastUsed, 0, sizeof(lastUsed));
}
