#pragma once

#include <Arduino.h>
#include <time.h>

// client, action and who are untrusted request text: escape them on output.
// Repeated identical failures coalesce into one entry with a growing count.
// Who is behind an entry. Attempt is a failed sign-in: the name was only *tried*, nobody acted as that user.
enum class LogWho : uint8_t { None, User, Key, Attempt };

struct LogEntry {
  uint32_t seq;
  uint32_t uptimeMs;
  time_t firstEpoch;  // 0 if NTP hadn't synced yet
  time_t lastEpoch;
  char client[16];
  char action[32];    // empty for unauthenticated requests
  char who[65];       // user name or key name, empty for LogWho::None
  LogWho whoKind;
  uint16_t status;
  uint16_t durationMs;
  uint16_t count;
};

static const size_t LOG_CAPACITY = 100;

// Not thread-safe: loop task only.
void logAdd(const char *client, const char *action, uint16_t status, uint32_t durationMs,
            const char *who = "", LogWho whoKind = LogWho::None);

size_t logCount();

bool logGet(size_t index, LogEntry &out);  // index 0 is the newest

bool logLastSuccess(const char *action, LogEntry &out);

void logClear();
