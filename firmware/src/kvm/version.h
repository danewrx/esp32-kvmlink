#pragma once

#include <ArduinoJson.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

using KvmVersion = uint64_t;

inline bool parseKvmVersion(JsonVariantConst value, KvmVersion &version) {
  // Existing stored manifests use a whole-number version, equivalent to N.0.0.
  if (value.is<uint32_t>()) {
    uint32_t major = value.as<uint32_t>();
    if (!major || major > 1000000) return false;
    version = (KvmVersion)major << 40;
    return true;
  }
  if (!value.is<const char *>()) return false;
  JsonString text = value.as<JsonString>();
  const char *cursor = text.c_str();
  if (strlen(cursor) != text.size()) return false;
  KvmVersion parsed = 0;
  for (unsigned part = 0; part < 3; part++) {
    if (*cursor < '0' || *cursor > '9') return false;
    if (*cursor == '0' && cursor[1] >= '0' && cursor[1] <= '9') return false;
    uint32_t number = 0;
    while (*cursor >= '0' && *cursor <= '9') {
      number = number * 10 + (*cursor++ - '0');
      if (number > 1000000) return false;
    }
    parsed = (parsed << 20) | number;
    if (part < 2) {
      if (*cursor++ != '.') return false;
    } else if (*cursor) return false;
  }
  version = parsed;
  return true;
}

inline void formatKvmVersion(KvmVersion version, char (&text)[24]) {
  snprintf(text, sizeof(text), "%lu.%lu.%lu", (unsigned long)(version >> 40),
           (unsigned long)((version >> 20) & 0xfffff), (unsigned long)(version & 0xfffff));
}
