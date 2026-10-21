#include "api_key_store.h"

#include <Preferences.h>
#include "clock_util.h"
#include "crypto_util.h"
#include "scopes.h"

static const char *NAMESPACE = "kvm_keys";
static const size_t MAX_NAME_CHARS = 32;
static const size_t MAX_NAME_BYTES = 64;
static const size_t ID_HEX = 8;
static const size_t SECRET_BYTES = 32;
static const char PREFIX[] = "kvm_";

struct KeyRecord {
  char id[ID_HEX + 1];
  char name[MAX_NAME_BYTES + 1];
  char owner[33];
  uint8_t hash[SHA256_LEN];
  uint32_t scopes;
  uint32_t created;
  uint32_t expires;
};

static KeyRecord records[MAX_API_KEYS];
static bool used[MAX_API_KEYS];
static uint32_t lastUsed[MAX_API_KEYS];

static String slotKey(size_t index) {
  return "k" + String(index);
}

void apiKeyStoreLoad() {
  memset(used, 0, sizeof(used));
  memset(lastUsed, 0, sizeof(lastUsed));
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, true)) return;
  for (size_t i = 0; i < MAX_API_KEYS; i++) {
    String key = slotKey(i);
    if (prefs.getBytesLength(key.c_str()) == sizeof(KeyRecord)) {
      prefs.getBytes(key.c_str(), &records[i], sizeof(KeyRecord));
      used[i] = true;
    }
  }
  prefs.end();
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

bool apiKeyNameValid(const String &name) {
  const size_t length = name.length();
  if (length == 0 || length > MAX_NAME_BYTES) return false;

  size_t chars = 0;
  for (size_t i = 0; i < length;) {
    uint8_t c = name[i];
    size_t extra;
    if (c < 0x80) extra = 0;
    else if (c >= 0xC2 && c <= 0xDF) extra = 1;
    else if ((c & 0xF0) == 0xE0) extra = 2;
    else if (c >= 0xF0 && c <= 0xF4) extra = 3;
    else return false;

    if (i + extra >= length) return false;
    if (extra == 0 && (c < 0x20 || c == 0x7F)) return false;
    for (size_t j = 1; j <= extra; j++) {
      if (((uint8_t)name[i + j] & 0xC0) != 0x80) return false;
    }
    i += extra + 1;
    chars++;
  }
  return chars <= MAX_NAME_CHARS;
}

KeyCreate apiKeyCreate(const String &name, const String &owner, uint32_t scopes, uint32_t expiresInDays,
                       String &keyOut, ApiKeyInfo &info) {
  if (!apiKeyNameValid(name) || scopes == 0 || (scopes & ~SCOPE_ALL) || expiresInDays > MAX_KEY_EXPIRY_DAYS) {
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
  prefs.remove(slotKey(slot).c_str());
  prefs.end();
  used[slot] = false;
  lastUsed[slot] = 0;
  memset(&records[slot], 0, sizeof(KeyRecord));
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
