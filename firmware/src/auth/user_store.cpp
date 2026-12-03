#include "auth/user_store.h"

#include <Preferences.h>
#include "auth/records.h"
#include "core/crypto_util.h"

static const char *NAMESPACE = "kvm_auth";
static const size_t SALT_LEN = RECORD_SALT_LEN;
static const uint32_t ITERATIONS = 5000;

static_assert(RECORD_HASH_LEN == SHA256_LEN, "stored hashes are SHA-256 sized");

static UserRecord users[MAX_USERS];
static bool used[MAX_USERS];
static bool multipleAccounts = false;

static String lower(const String &s) {
  String out = s;
  out.toLowerCase();
  return out;
}

static String slotKey(size_t index) {
  return "u" + String(index);
}

static bool saveSlot(size_t index);

void userStoreLoad() {
  memset(used, 0, sizeof(used));
  multipleAccounts = false;
  bool upgraded[MAX_USERS] = {};
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, true)) return;
  multipleAccounts = prefs.getBool("multi_account", false);
  for (size_t i = 0; i < MAX_USERS; i++) {
    String key = slotKey(i);
    if (!prefs.isKey(key.c_str())) continue;
    size_t length = prefs.getBytesLength(key.c_str());
    if (length == sizeof(UserRecord)) {
      prefs.getBytes(key.c_str(), &users[i], sizeof(UserRecord));
      used[i] = (users[i].version == USER_RECORD_VERSION && users[i].role == (uint8_t)Role::Admin) ||
                (users[i].version == OPERATOR_RECORD_VERSION && users[i].role == (uint8_t)Role::Operator);
      if (!used[i]) Serial.printf("Users: slot %u has record version %u, which this firmware cannot read\n", (unsigned)i, users[i].version);
    } else if (length == sizeof(UserRecordV0)) {
      UserRecordV0 old;
      prefs.getBytes(key.c_str(), &old, sizeof(old));
      users[i] = migrateUserRecord(old);
      used[i] = upgraded[i] = users[i].role == (uint8_t)Role::Admin;
    } else {
      Serial.printf("Users: slot %u has an unreadable record (%u bytes)\n", (unsigned)i, (unsigned)length);
    }
  }
  prefs.end();

  for (size_t i = 0; i < MAX_USERS; i++) {
    if (upgraded[i] && saveSlot(i)) Serial.printf("Users: upgraded slot %u to record version %u\n", (unsigned)i, USER_RECORD_VERSION);
  }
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
  rec.version = role == Role::Operator ? OPERATOR_RECORD_VERSION : USER_RECORD_VERSION;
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
  Role storedRole = (Role)users[slot].role;
  if (storedRole != Role::Admin && storedRole != Role::Operator) return false;
  if (role) *role = storedRole;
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
  bool removed = prefs.remove(slotKey(slot).c_str());
  prefs.end();
  if (!removed) return false;
  used[slot] = false;
  memset(&users[slot], 0, sizeof(UserRecord));
  return true;
}

bool userUpdate(const String &name, const String &newName, const String &newPassword) {
  int slot = findUser(lower(name));
  if (slot < 0 || !userNameValid(newName)) return false;
  String key = lower(newName);
  int other = findUser(key);
  if (other >= 0 && other != slot) return false;

  UserRecord rec = users[slot];
  strlcpy(rec.name, key.c_str(), sizeof(rec.name));
  if (!newPassword.isEmpty() && (!passwordValid(newPassword) || !hashPassword(newPassword, rec))) return false;

  UserRecord previous = users[slot];
  users[slot] = rec;
  if (saveSlot(slot)) return true;
  users[slot] = previous;
  return false;
}

bool userRole(const String &name, Role &role) {
  int slot = findUser(lower(name));
  if (slot < 0) return false;
  role = (Role)users[slot].role;
  return true;
}

String defaultAdminName() {
  for (size_t i = 0; i < MAX_USERS; i++) {
    if (used[i] && users[i].role == (uint8_t)Role::Admin) return users[i].name;
  }
  return "";
}

bool multiAccountEnabled() { return multipleAccounts; }

bool setMultiAccountEnabled(bool enabled) {
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) return false;
  bool saved = prefs.putBool("multi_account", enabled) == 1;
  prefs.end();
  if (saved) multipleAccounts = enabled;
  return saved;
}

size_t userCount() {
  size_t n = 0;
  for (size_t i = 0; i < MAX_USERS; i++) n += used[i];
  return n;
}

bool userNameAt(size_t index, String &name, Role *role) {
  for (size_t i = 0, seen = 0; i < MAX_USERS; i++) {
    if (!used[i]) continue;
    if (seen++ == index) {
      name = users[i].name;
      if (role) *role = (Role)users[i].role;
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
  multipleAccounts = false;
}
