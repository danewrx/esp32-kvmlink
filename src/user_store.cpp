#include "user_store.h"

#include <Preferences.h>
#include "crypto_util.h"

static const char *NAMESPACE = "kvm_auth";
static const size_t MAX_NAME = 32;
static const size_t MIN_PASSWORD = 8;
static const size_t MAX_PASSWORD = 128;
static const size_t SALT_LEN = 16;
static const uint32_t ITERATIONS = 5000;

struct UserRecord {
  char name[MAX_NAME + 1];
  uint8_t role;
  uint32_t iterations;
  uint8_t salt[SALT_LEN];
  uint8_t hash[SHA256_LEN];
};

static UserRecord users[MAX_USERS];
static bool used[MAX_USERS];

static String lower(const String &s) {
  String out = s;
  out.toLowerCase();
  return out;
}

bool userNameValid(const String &name) {
  if (name.isEmpty() || name.length() > MAX_NAME) return false;
  for (size_t i = 0; i < name.length(); i++) {
    char c = name[i];
    bool ok = isalnum((unsigned char)c) || c == '.' || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

bool passwordValid(const String &password) {
  return password.length() >= MIN_PASSWORD && password.length() <= MAX_PASSWORD;
}

static String slotKey(size_t index) {
  return "u" + String(index);
}

void userStoreLoad() {
  memset(used, 0, sizeof(used));
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, true)) return;
  for (size_t i = 0; i < MAX_USERS; i++) {
    String key = slotKey(i);
    if (prefs.getBytesLength(key.c_str()) == sizeof(UserRecord)) {
      prefs.getBytes(key.c_str(), &users[i], sizeof(UserRecord));
      used[i] = true;
    }
  }
  prefs.end();
}

static bool saveSlot(size_t index) {
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) return false;
  bool ok = prefs.putBytes(slotKey(index).c_str(), &users[index], sizeof(UserRecord)) == sizeof(UserRecord);
  prefs.end();
  return ok;
}

static int findUser(const String &lowerName) {
  for (size_t i = 0; i < MAX_USERS; i++) {
    if (used[i] && lowerName == users[i].name) return i;
  }
  return -1;
}

static bool hashPassword(const String &password, UserRecord &rec) {
  randomBytes(rec.salt, SALT_LEN);
  rec.iterations = ITERATIONS;
  return pbkdf2Sha256(password.c_str(), password.length(), rec.salt, SALT_LEN, rec.iterations, rec.hash, SHA256_LEN);
}

bool userCreate(const String &name, const String &password, Role role) {
  if (!userNameValid(name) || !passwordValid(password)) return false;
  String key = lower(name);
  if (findUser(key) >= 0) return false;

  int slot = -1;
  for (size_t i = 0; i < MAX_USERS && slot < 0; i++) {
    if (!used[i]) slot = i;
  }
  if (slot < 0) return false;

  UserRecord rec = {};
  strlcpy(rec.name, key.c_str(), sizeof(rec.name));
  rec.role = (uint8_t)role;
  if (!hashPassword(password, rec)) return false;

  users[slot] = rec;
  if (!saveSlot(slot)) return false;
  used[slot] = true;
  return true;
}

bool userVerify(const String &name, const String &password, Role *role) {
  int slot = findUser(lower(name));

  static const uint8_t dummySalt[SALT_LEN] = {};
  uint8_t computed[SHA256_LEN];
  const uint8_t *salt = slot >= 0 ? users[slot].salt : dummySalt;
  uint32_t iterations = slot >= 0 ? users[slot].iterations : ITERATIONS;
  if (!pbkdf2Sha256(password.c_str(), password.length(), salt, SALT_LEN, iterations, computed, SHA256_LEN)) return false;

  if (slot < 0 || !constantTimeEqual(computed, users[slot].hash, SHA256_LEN)) return false;
  if (role) *role = (Role)users[slot].role;
  return true;
}

bool userSetPassword(const String &name, const String &password) {
  int slot = findUser(lower(name));
  if (slot < 0 || !passwordValid(password)) return false;

  UserRecord rec = users[slot];
  if (!hashPassword(password, rec)) return false;
  UserRecord previous = users[slot];
  users[slot] = rec;
  if (!saveSlot(slot)) {
    users[slot] = previous;
    return false;
  }
  return true;
}

bool userDelete(const String &name) {
  int slot = findUser(lower(name));
  if (slot < 0) return false;

  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) return false;
  prefs.remove(slotKey(slot).c_str());
  prefs.end();
  used[slot] = false;
  memset(&users[slot], 0, sizeof(UserRecord));
  return true;
}

size_t userCount() {
  size_t n = 0;
  for (size_t i = 0; i < MAX_USERS; i++) n += used[i];
  return n;
}

bool userNameAt(size_t index, String &name) {
  for (size_t i = 0, seen = 0; i < MAX_USERS; i++) {
    if (!used[i]) continue;
    if (seen++ == index) {
      name = users[i].name;
      return true;
    }
  }
  return false;
}

void userStoreReset() {
  Preferences prefs;
  if (prefs.begin(NAMESPACE, false)) {
    prefs.clear();
    prefs.end();
  }
  memset(used, 0, sizeof(used));
}
