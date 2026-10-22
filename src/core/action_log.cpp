#include "core/action_log.h"

#include <string.h>
#include "core/clock_util.h"

static LogEntry ring[LOG_CAPACITY];
static size_t head = 0;
static size_t used = 0;
static uint32_t nextSeq = 1;

static uint16_t clampMs(uint32_t ms) {
  return ms > 0xFFFF ? 0xFFFF : ms;
}

void logAdd(const char *client, const char *action, uint16_t status, uint32_t durationMs, const char *who,
            LogWho whoKind) {
  if (used && status != 200) {
    LogEntry &last = ring[(head + LOG_CAPACITY - 1) % LOG_CAPACITY];
    if (last.status == status && strcmp(last.client, client) == 0 && last.whoKind == whoKind &&
        strcmp(last.who, who) == 0 && strncmp(last.action, action, sizeof(last.action) - 1) == 0) {
      if (last.count < 0xFFFF) last.count++;
      last.uptimeMs = millis();
      last.lastEpoch = clockNow();
      last.durationMs = clampMs(durationMs);
      return;
    }
  }

  LogEntry &e = ring[head];
  e.seq = nextSeq++;
  e.uptimeMs = millis();
  e.firstEpoch = e.lastEpoch = clockNow();
  strlcpy(e.client, client, sizeof(e.client));
  strlcpy(e.action, action, sizeof(e.action));
  strlcpy(e.who, who, sizeof(e.who));
  e.whoKind = whoKind;
  e.status = status;
  e.durationMs = clampMs(durationMs);
  e.count = 1;

  head = (head + 1) % LOG_CAPACITY;
  if (used < LOG_CAPACITY) used++;
}

size_t logCount() {
  return used;
}

bool logLastSuccess(const char *action, LogEntry &out) {
  for (size_t i = 0; i < used; i++) {
    const LogEntry &e = ring[(head + LOG_CAPACITY - 1 - i) % LOG_CAPACITY];
    if (e.status == 200 && strcmp(e.action, action) == 0) {
      out = e;
      return true;
    }
  }
  return false;
}

bool logGet(size_t index, LogEntry &out) {
  if (index >= used) return false;
  out = ring[(head + LOG_CAPACITY - 1 - index) % LOG_CAPACITY];
  return true;
}

void logClear() {
  head = 0;
  used = 0;
  nextSeq = 1;
}
