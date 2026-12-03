#pragma once

#include <cstring>
#include <map>
#include <string>
#include <vector>

class Preferences {
 public:
  inline static std::map<std::string, std::vector<uint8_t>> stored;
  inline static bool failOpen = false;
  inline static std::string failRemove;

  bool begin(const char *, bool = false) { return !failOpen; }
  void end() {}
  bool isKey(const char *key) { return stored.count(key); }
  size_t getBytesLength(const char *key) { return stored.count(key) ? stored.at(key).size() : 0; }
  size_t getBytes(const char *key, void *out, size_t size) {
    size_t count = std::min(size, getBytesLength(key));
    if (count) memcpy(out, stored.at(key).data(), count);
    return count;
  }
  size_t putBytes(const char *key, const void *data, size_t size) {
    const auto *bytes = static_cast<const uint8_t *>(data);
    stored[key] = std::vector<uint8_t>(bytes, bytes + size);
    return size;
  }
  bool getBool(const char *key, bool fallback = false) {
    uint8_t value = 0;
    return getBytes(key, &value, sizeof(value)) == sizeof(value) ? value != 0 : fallback;
  }
  size_t putBool(const char *key, bool value) {
    const uint8_t byte = value;
    return putBytes(key, &byte, sizeof(byte));
  }
  bool remove(const char *key) { return failRemove != key && stored.erase(key); }
  bool clear() { stored.clear(); return true; }
};
