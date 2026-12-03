#include "kvm/manifest.h"

#include <string.h>

static bool fail(const char *&error, const char *message) {
  error = message;
  return false;
}

static const char *text(JsonVariantConst v, size_t max) {
  if (!v.is<const char *>()) return nullptr;
  JsonString s = v.as<JsonString>();
  const char *p = s.c_str();
  if (!s.size() || s.size() > max || strlen(p) != s.size()) return nullptr;
  for (size_t i = 0; i < s.size(); i++)
    if ((unsigned char)p[i] < 32) return nullptr;
  return p;
}

static const char *id(JsonVariantConst v, size_t max) {
  const char *p = text(v, max);
  if (!p || *p == '-' || p[strlen(p) - 1] == '-' || strstr(p, "--")) return nullptr;
  for (const char *c = p; *c; c++) {
    if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-')) return nullptr;
  }
  return p;
}

static bool number(JsonVariantConst v, unsigned min, unsigned max) {
  return v.is<unsigned>() && v.as<unsigned>() >= min && v.as<unsigned>() <= max;
}

static bool usage(JsonVariantConst v) { return number(v, 4, 0x73) || number(v, 0xe0, 0xe7); }

struct ManifestReader {
  const char *data;
  size_t size;
  size_t position;
  int read() { return position < size ? (unsigned char)data[position++] : -1; }
};

bool KvmManifest::parse(const char *json, size_t size, const char *&error) {
  error = nullptr;
  value = {};
  if (!json || !size || size > KVM_MANIFEST_MAX_BYTES)
    return fail(error, "Manifest size is outside the supported range.");
  ManifestReader reader{json, size, 0};
  auto parsed = deserializeJson(document, reader, DeserializationOption::NestingLimit(6));
  while (reader.position < size) {
    char c = json[reader.position++];
    if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
      return fail(error, "The manifest contains data after the JSON object.");
  }
  if (parsed || !document.is<JsonObject>()) return fail(error, "The manifest is not a valid JSON object.");
  if (!number(document["schemaVersion"], 1, 1)) return fail(error, "This manifest schema needs different firmware.");
  if (!parseKvmVersion(document["profileVersion"], profileVersion)) return fail(error, "The profile version is invalid.");
  formatKvmVersion(profileVersion, versionText);
  value.version = versionText;
  if (strcmp(document["engine"] | "", "usb-hotkeys-v1"))
    return fail(error, "This control engine is not supported by this firmware.");
  value.id = id(document["id"], KVM_ID_MAX);
  value.name = text(document["name"], 96);
  value.brand = text(document["brand"], 48);
  value.model = text(document["model"], 64);
  if (!value.id || !value.name || !value.brand || !value.model) return fail(error, "The profile identity is invalid.");
  value.author = "Unknown";
  if (!document["author"].as<JsonVariantConst>().isUnbound()) {
    value.author = text(document["author"], 96);
    if (!value.author) return fail(error, "The profile author is invalid.");
  }
  value.description = "";
  if (!document["description"].as<JsonVariantConst>().isUnbound()) {
    value.description = text(document["description"], 256);
    if (!value.description) return fail(error, "The profile description is invalid.");
  }
  JsonObjectConst hotkeys = document["hotkeys"].as<JsonObjectConst>();
  if (!number(hotkeys["prefixTaps"], 1, 8) || !number(hotkeys["holdMs"], 1, 250) || !number(hotkeys["gapMs"], 1, 250)) {
    return fail(error, "Hotkey timings exceed the supported limits.");
  }
  value.control = KvmControl::UsbHotkeys;
  value.hotkeys = {hotkeys["prefixTaps"].as<uint8_t>(), hotkeys["holdMs"].as<uint16_t>(),
                   hotkeys["gapMs"].as<uint16_t>()};
  auto groupList = document["groups"].as<JsonArrayConst>();
  auto actionList = document["actions"].as<JsonArrayConst>();
  if (!groupList.size() || groupList.size() > KVM_MAX_GROUPS || !actionList.size() ||
      actionList.size() > KVM_MAX_ACTIONS) {
    return fail(error, "The number of groups or actions exceeds the supported limits.");
  }
  size_t g = 0;
  for (JsonObjectConst group : groupList) {
    groups[g] = {id(group["id"], 24), text(group["label"], 96)};
    if (!groups[g].id || !groups[g].label || !strcmp(groups[g].id, "actions"))
      return fail(error, "An action group is invalid.");
    for (size_t j = 0; j < g; j++)
      if (!strcmp(groups[j].id, groups[g].id)) return fail(error, "Group IDs must be unique.");
    g++;
  }
  uint64_t used = 0;
  size_t i = 0;
  for (JsonObjectConst action : actionList) {
    Action &a = actions[i];
    a = {};
    a.id = id(action["id"], 24);
    a.label = text(action["label"], 96);
    a.group = id(action["group"], 24);
    if (!a.id || !a.label || !a.group || !strcmp(a.id, "actions")) return fail(error, "An action identity is invalid.");
    bool found = false;
    for (size_t j = 0; j < g; j++) {
      found |= !strcmp(groups[j].id, a.group);
      if (!strcmp(groups[j].id, a.id)) return fail(error, "Action and group IDs must be distinct.");
    }
    if (!found) return fail(error, "An action references an unknown group.");
    for (size_t j = 0; j < i; j++)
      if (!strcmp(actions[j].id, a.id)) return fail(error, "Action IDs must be unique.");
    if (!number(action["scopeBit"], 0, 63) || action["scopeBit"].as<unsigned>() == 18)
      return fail(error, "An action uses an invalid or reserved permission bit.");
    a.scope = 1ull << action["scopeBit"].as<unsigned>();
    if (used & a.scope) return fail(error, "Permission bits must be unique.");
    used |= a.scope;
    if (!usage(action["prefix"])) return fail(error, "A hotkey prefix is invalid.");
    a.prefix = action["prefix"].as<uint8_t>();
    if (!action["keys"].is<JsonArrayConst>()) return fail(error, "Action keys must be an array.");
    auto keys = action["keys"].as<JsonArrayConst>();
    if (keys.size() > KVM_MAX_KEYS) return fail(error, "A hotkey sequence is too long.");
    size_t k = 0;
    for (JsonVariantConst key : keys) {
      if (!usage(key)) return fail(error, "A hotkey usage code is invalid.");
      a.keys[k++] = key.as<uint8_t>();
    }
    if (!action["confirm"].isNull()) {
      a.confirm = text(action["confirm"], 256);
      if (!a.confirm) return fail(error, "An action confirmation is invalid.");
    }
    i++;
  }
  for (size_t j = 0; j < g; j++) {
    bool usedGroup = false;
    for (size_t n = 0; n < i; n++) usedGroup |= !strcmp(actions[n].group, groups[j].id);
    if (!usedGroup) return fail(error, "Every group must contain an action.");
  }
  value.groups = groups;
  value.groupCount = g;
  value.actions = actions;
  value.actionCount = i;
  return true;
}

bool KvmManifest::compatibleWith(const KvmProfile &previous, const char *&error) const {
  if (strcmp(value.id, previous.id)) return fail(error, "Profile IDs do not match.");
  // Keep every old action/bit association so previously granted API permissions retain their meaning.
  for (size_t i = 0; i < previous.actionCount; i++) {
    const Action &old = previous.actions[i];
    bool found = false;
    for (size_t j = 0; j < value.actionCount; j++) {
      const Action &next = value.actions[j];
      if (!strcmp(old.id, next.id)) found = next.scope == old.scope;
    }
    if (!found) return fail(error, "This update removes an action or changes an existing permission bit.");
  }
  return true;
}
