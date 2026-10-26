#include "auth/login_limiter.h"

#include <Arduino.h>

static const size_t MAX_CLIENTS = 8;
static const uint32_t FORGET_AFTER_MS = 60UL * 60UL * 1000UL;

struct Tracked {
  bool used;
  uint32_t ip;
  uint8_t failures;
  uint8_t lockLevel;
  bool locked;
  uint32_t lockedUntil;
  uint32_t lastActivity;
};

static Tracked clients[MAX_CLIENTS];
static uint32_t recentFailures[LOGIN_GLOBAL_MAX];
static size_t recentCount = 0;
static size_t recentNext = 0;

static uint32_t secondsLeft(uint32_t now, uint32_t until) {
  int32_t ms = (int32_t)(until - now);
  return ms <= 0 ? 0 : (ms + 999) / 1000;
}

static Tracked *find(uint32_t ip, uint32_t now, bool create) {
  Tracked *oldest = &clients[0];
  for (Tracked &c : clients) {
    if (c.used && (uint32_t)(now - c.lastActivity) > FORGET_AFTER_MS) c.used = false;
    if (c.used && c.ip == ip) return &c;
    if (!c.used) oldest = &c;
    else if (oldest->used && (uint32_t)(now - c.lastActivity) > (uint32_t)(now - oldest->lastActivity)) oldest = &c;
  }
  if (!create) return nullptr;
  memset(oldest, 0, sizeof(*oldest));
  oldest->used = true;
  oldest->ip = ip;
  oldest->lastActivity = now;
  return oldest;
}

uint32_t loginRetryAfter(uint32_t ip) {
  uint32_t now = millis();
  uint32_t wait = 0;

  Tracked *c = find(ip, now, false);
  if (c && c->locked) {
    wait = secondsLeft(now, c->lockedUntil);
    if (!wait) c->locked = false;
  }

  if (recentCount == LOGIN_GLOBAL_MAX) {
    uint32_t age = now - recentFailures[recentNext];
    if (age < LOGIN_GLOBAL_WINDOW_S * 1000UL) {
      uint32_t global = secondsLeft(now, now + (LOGIN_GLOBAL_WINDOW_S * 1000UL - age));
      if (global > wait) wait = global;
    }
  }
  return wait;
}

void loginFailed(uint32_t ip) {
  uint32_t now = millis();

  recentFailures[recentNext] = now;
  recentNext = (recentNext + 1) % LOGIN_GLOBAL_MAX;
  if (recentCount < LOGIN_GLOBAL_MAX) recentCount++;

  Tracked *c = find(ip, now, true);
  c->lastActivity = now;
  if (++c->failures >= LOGIN_MAX_FAILURES) {
    uint32_t lock = LOGIN_LOCK_BASE_S;
    for (uint8_t i = 0; i < c->lockLevel && lock < LOGIN_LOCK_MAX_S; i++) lock *= 2;
    if (lock > LOGIN_LOCK_MAX_S) lock = LOGIN_LOCK_MAX_S;
    c->locked = true;
    c->lockedUntil = now + lock * 1000UL;
    if (c->lockLevel < 255) c->lockLevel++;
    c->failures = 0;
  }
}

void loginSucceeded(uint32_t ip) {
  Tracked *c = find(ip, millis(), false);
  if (c) c->used = false;
}
