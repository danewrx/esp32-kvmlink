#include "auth/session_store.h"

#include "core/crypto_util.h"

static const size_t TOKEN_BYTES = 32;

struct Session {
  bool used;
  uint8_t hash[SHA256_LEN];
  char user[33];
  uint8_t role;
  uint32_t created;
  uint32_t lastUsed;
};

static Session sessions[MAX_SESSIONS];

static void hashToken(const String &token, uint8_t out[SHA256_LEN]) {
  sha256((const uint8_t *)token.c_str(), token.length(), out);
}

static bool expired(const Session &s, uint32_t now) {
  return (uint32_t)(now - s.lastUsed) > SESSION_IDLE_MS || (uint32_t)(now - s.created) > SESSION_MAX_AGE_MS;
}

static Session *find(const String &token) {
  if (token.length() != TOKEN_BYTES * 2) return nullptr;
  uint8_t hash[SHA256_LEN];
  hashToken(token, hash);
  Session *match = nullptr;
  for (Session &s : sessions) {
    if (s.used && constantTimeEqual(s.hash, hash, SHA256_LEN)) match = &s;
  }
  return match;
}

String sessionCreate(const String &user, Role role) {
  uint32_t now = millis();
  Session *slot = nullptr;
  for (Session &s : sessions) {
    if (s.used && expired(s, now)) s.used = false;
    if (!s.used && !slot) slot = &s;
  }
  if (!slot) {
    slot = &sessions[0];
    for (Session &s : sessions) {
      if ((uint32_t)(now - s.lastUsed) > (uint32_t)(now - slot->lastUsed)) slot = &s;
    }
  }

  uint8_t raw[TOKEN_BYTES];
  randomBytes(raw, sizeof(raw));
  String token = toHex(raw, sizeof(raw));

  memset(slot, 0, sizeof(*slot));
  slot->used = true;
  hashToken(token, slot->hash);
  strlcpy(slot->user, user.c_str(), sizeof(slot->user));
  slot->role = (uint8_t)role;
  slot->created = slot->lastUsed = now;
  return token;
}

bool sessionLookup(const String &token, String &user, Role &role, bool refresh) {
  Session *s = find(token);
  if (!s) return false;
  uint32_t now = millis();
  if (expired(*s, now)) {
    s->used = false;
    return false;
  }
  if (refresh) s->lastUsed = now;
  user = s->user;
  role = (Role)s->role;
  return true;
}

bool sessionDestroy(const String &token) {
  Session *s = find(token);
  if (!s) return false;
  s->used = false;
  return true;
}

void sessionDestroyUserExcept(const String &user, const String &keepToken) {
  Session *keep = find(keepToken);
  for (Session &s : sessions) {
    if (s.used && &s != keep && user == s.user) s.used = false;
  }
}

void sessionDestroyUser(const String &user) {
  for (Session &s : sessions) {
    if (s.used && user == s.user) s.used = false;
  }
}
