#pragma once

#include <Arduino.h>
#include <time.h>

// client and action are untrusted request text: escape them on output.
// Repeated identical failures coalesce into one entry with a growing count.
struct LogEntry {
  uint32_t seq;
  uint32_t uptimeMs;
  time_t firstEpoch;  // 0 if NTP hadn't synced yet
  time_t lastEpoch;
  char client[16];
  char action[32];    // empty for unauthenticated requests
  uint16_t status;
  uint16_t durationMs;
  uint16_t count;
};

static const size_t LOG_CAPACITY = 100;

// Not thread-safe: loop task only.
void logAdd(const char *client, const char *action, uint16_t status, uint32_t durationMs);

size_t logCount();

bool logGet(size_t index, LogEntry &out);  // index 0 is the newest

bool logLastSuccess(const char *action, LogEntry &out);
