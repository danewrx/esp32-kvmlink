#include <unity.h>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include "kvm/manifest.h"
#include "kvm/profiles.h"

static std::string fixture;
void setUp() {
  std::ifstream file(KVM_TEST_CATALOG_DIR "/brands/tesmart/models/dks202-m24/manifest.json");
  fixture.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}
void tearDown() {}

static bool parse(JsonDocument &doc, const char *&error) {
  std::string json; serializeJson(doc, json);
  auto manifest = std::unique_ptr<KvmManifest>(new KvmManifest());
  return manifest->parse(json.c_str(), json.size(), error);
}

void test_catalogue_matches_fallback() {
  KvmManifest manifest;
  const char *error = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(manifest.parse(fixture.c_str(), fixture.size(), error), error);
  const auto &profile = manifest.profile();
  const auto &fallback = kvmProfileAt(0);
  TEST_ASSERT_EQUAL_STRING(fallback.id, profile.id);
  TEST_ASSERT_EQUAL_STRING(fallback.name, profile.name);
  TEST_ASSERT_EQUAL_STRING(fallback.brand, profile.brand);
  TEST_ASSERT_EQUAL_STRING(fallback.model, profile.model);
  TEST_ASSERT_EQUAL_STRING(fallback.author, profile.author);
  TEST_ASSERT_EQUAL_STRING(fallback.description, profile.description);
  TEST_ASSERT_EQUAL_STRING(fallback.version, profile.version);
  TEST_ASSERT_EQUAL(fallback.actionCount, profile.actionCount);
  TEST_ASSERT_EQUAL(fallback.groupCount, profile.groupCount);
  TEST_ASSERT_EQUAL(fallback.hotkeys.prefixTaps, profile.hotkeys.prefixTaps);
  TEST_ASSERT_EQUAL(fallback.hotkeys.holdMs, profile.hotkeys.holdMs);
  TEST_ASSERT_EQUAL(fallback.hotkeys.gapMs, profile.hotkeys.gapMs);
  for (size_t i = 0; i < profile.actionCount; i++) {
    const auto &a = profile.actions[i]; const auto &b = fallback.actions[i];
    TEST_ASSERT_EQUAL_STRING(b.id, a.id);
    TEST_ASSERT_EQUAL_STRING(b.label, a.label);
    TEST_ASSERT_EQUAL_STRING(b.group, a.group);
    TEST_ASSERT_EQUAL_STRING(b.confirm, a.confirm);
    TEST_ASSERT_EQUAL_UINT64(b.scope, a.scope);
    TEST_ASSERT_EQUAL(b.prefix, a.prefix);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(b.keys, a.keys, KVM_MAX_KEYS);
  }
}

void test_schema_engine_and_bounds() {
  JsonDocument doc; deserializeJson(doc, fixture);
  const char *error = nullptr;
  doc["schemaVersion"] = 2; TEST_ASSERT_FALSE(parse(doc, error));
  doc["schemaVersion"] = 1; doc["engine"] = "code"; TEST_ASSERT_FALSE(parse(doc, error));
  doc["engine"] = "usb-hotkeys-v1"; doc["hotkeys"]["holdMs"] = 10000; TEST_ASSERT_FALSE(parse(doc, error));
  doc["hotkeys"]["holdMs"] = 50; doc["actions"][0]["keys"].as<JsonArray>().add(1); TEST_ASSERT_FALSE(parse(doc, error));
}

void test_dotted_versions_and_legacy_versions() {
  JsonDocument doc; deserializeJson(doc, fixture);
  const char *error = nullptr;
  KvmManifest manifest;
  doc["profileVersion"] = "1.10.2";
  std::string json; serializeJson(doc, json);
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_EQUAL_STRING("1.10.2", manifest.profile().version);
  KvmVersion newer = manifest.version();
  doc["profileVersion"] = "1.9.99";
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_TRUE(newer > manifest.version());
  doc["profileVersion"] = 3;
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_EQUAL_STRING("3.0.0", manifest.profile().version);
  KvmVersion legacy = manifest.version();
  doc["profileVersion"] = "3.0.0";
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_TRUE(legacy == manifest.version());
  for (const char *version : {"0.0.0", "1.0.10", "2.0.0", "1000000.1000000.1000000"}) {
    doc["profileVersion"] = version;
    json.clear(); serializeJson(doc, json);
    TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
    TEST_ASSERT_EQUAL_STRING(version, manifest.profile().version);
  }
  for (const char *version : {"1.0", "1.0.0.0", "01.0.0", "v1.0.0", "1.0.0-beta", "1.1000001.0", "1.-1.0", "1..0", "9999999999999999.0.0"}) {
    doc["profileVersion"] = version;
    TEST_ASSERT_FALSE(parse(doc, error));
  }
  doc["profileVersion"] = 0; TEST_ASSERT_FALSE(parse(doc, error));
  doc["profileVersion"] = true; TEST_ASSERT_FALSE(parse(doc, error));
  doc["profileVersion"] = 1.5; TEST_ASSERT_FALSE(parse(doc, error));
  doc["profileVersion"] = nullptr; TEST_ASSERT_FALSE(parse(doc, error));
  doc["profileVersion"] = std::string("1.0.0\0suffix", 12); TEST_ASSERT_FALSE(parse(doc, error));
}

void test_optional_author_and_invalid_metadata() {
  JsonDocument doc; deserializeJson(doc, fixture);
  doc.remove("author");
  std::string json; serializeJson(doc, json);
  KvmManifest manifest; const char *error = nullptr;
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_EQUAL_STRING("Unknown", manifest.profile().author);
  doc["author"] = ""; TEST_ASSERT_FALSE(parse(doc, error));
  doc["author"] = nullptr; TEST_ASSERT_FALSE(parse(doc, error));
  doc["author"] = 42; TEST_ASSERT_FALSE(parse(doc, error));
  doc["author"] = "line\nbreak"; TEST_ASSERT_FALSE(parse(doc, error));
  doc["author"] = std::string(97, 'a'); TEST_ASSERT_FALSE(parse(doc, error));
  doc["author"] = "A contributor";
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_EQUAL_STRING("A contributor", manifest.profile().author);
}

void test_optional_description_and_invalid_metadata() {
  JsonDocument doc; deserializeJson(doc, fixture);
  doc.remove("description");
  std::string json; serializeJson(doc, json);
  KvmManifest manifest; const char *error = nullptr;
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_EQUAL_STRING("", manifest.profile().description);
  doc["description"] = ""; TEST_ASSERT_FALSE(parse(doc, error));
  doc["description"] = nullptr; TEST_ASSERT_FALSE(parse(doc, error));
  doc["description"] = 42; TEST_ASSERT_FALSE(parse(doc, error));
  doc["description"] = "line\nbreak"; TEST_ASSERT_FALSE(parse(doc, error));
  doc["description"] = std::string(257, 'a'); TEST_ASSERT_FALSE(parse(doc, error));
  doc["description"] = std::string(256, 'a');
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(manifest.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_EQUAL_STRING(std::string(256, 'a').c_str(), manifest.profile().description);
}

void test_reserved_duplicate_and_high_permissions() {
  JsonDocument doc; deserializeJson(doc, fixture); const char *error = nullptr;
  doc["actions"][0]["scopeBit"] = 18; TEST_ASSERT_FALSE(parse(doc, error));
  doc["actions"][0]["scopeBit"] = 1; TEST_ASSERT_FALSE(parse(doc, error));
  doc["actions"][0]["scopeBit"] = 63; TEST_ASSERT_TRUE(parse(doc, error));
}

void test_ids_groups_and_strings() {
  JsonDocument doc; deserializeJson(doc, fixture); const char *error = nullptr;
  doc["id"] = "../escape"; TEST_ASSERT_FALSE(parse(doc, error));
  doc["id"] = "valid-id"; doc["actions"][0]["id"] = "switch-pc"; TEST_ASSERT_FALSE(parse(doc, error));
  doc["actions"][0]["id"] = "pc1"; doc["actions"][0]["group"] = "missing"; TEST_ASSERT_FALSE(parse(doc, error));
  doc["actions"][0]["group"] = "switch-pc"; doc["name"] = ""; TEST_ASSERT_FALSE(parse(doc, error));
}

void test_update_preserves_permissions() {
  JsonDocument doc; deserializeJson(doc, fixture);
  const char *error = nullptr;
  KvmManifest original, updated;
  TEST_ASSERT_TRUE(original.parse(fixture.c_str(), fixture.size(), error));
  doc["actions"][0]["scopeBit"] = 63;
  std::string json; serializeJson(doc, json);
  TEST_ASSERT_TRUE(updated.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_FALSE(updated.compatibleWith(original.profile(), error));
  doc["actions"][0]["scopeBit"] = 0; doc["profileVersion"] = "3.0.2";
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(updated.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_TRUE(updated.compatibleWith(original.profile(), error));
  doc["actions"].as<JsonArray>().remove(0);
  json.clear(); serializeJson(doc, json);
  TEST_ASSERT_TRUE(updated.parse(json.c_str(), json.size(), error));
  TEST_ASSERT_FALSE(updated.compatibleWith(original.profile(), error));
}

void test_size_and_nesting_rejected() {
  KvmManifest manifest; const char *error = nullptr;
  std::string large(KVM_MANIFEST_MAX_BYTES + 1, ' ');
  TEST_ASSERT_FALSE(manifest.parse(large.c_str(), large.size(), error));
  TEST_ASSERT_FALSE(manifest.parse("[[[[[[[[[[[[[]]]]]]]]]]]]]", 25, error));
  TEST_ASSERT_FALSE(manifest.parse("{}", 2, error));
}

void test_trailing_data_is_rejected() {
  KvmManifest manifest; const char *error = nullptr;
  std::string json = fixture + "x";
  TEST_ASSERT_FALSE(manifest.parse(json.c_str(), json.size(), error));
  json = fixture + "{}";
  TEST_ASSERT_FALSE(manifest.parse(json.c_str(), json.size(), error));
}

void test_every_catalogue_profile_loads_with_the_firmware_parser() {
  std::ifstream file(KVM_TEST_CATALOG_DIR "/index.json");
  JsonDocument index;
  TEST_ASSERT_FALSE(bool(deserializeJson(index, file)));
  for (JsonObjectConst entry : index["profiles"].as<JsonArrayConst>()) {
    std::string path = std::string(KVM_TEST_CATALOG_DIR "/") + entry["manifest"].as<const char *>();
    std::ifstream manifestFile(path);
    std::string json((std::istreambuf_iterator<char>(manifestFile)), std::istreambuf_iterator<char>());
    KvmManifest manifest; const char *error = nullptr;
    TEST_ASSERT_TRUE_MESSAGE(manifest.parse(json.c_str(), json.size(), error), path.c_str());
    TEST_ASSERT_EQUAL_STRING(entry["id"].as<const char *>(), manifest.profile().id);
    TEST_ASSERT_EQUAL_STRING(entry["author"].as<const char *>(), manifest.profile().author);
    TEST_ASSERT_EQUAL_STRING(entry["description"].as<const char *>(), manifest.profile().description);
    TEST_ASSERT_EQUAL_STRING(entry["profileVersion"].as<const char *>(), manifest.profile().version);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_catalogue_matches_fallback);
  RUN_TEST(test_schema_engine_and_bounds);
  RUN_TEST(test_dotted_versions_and_legacy_versions);
  RUN_TEST(test_optional_author_and_invalid_metadata);
  RUN_TEST(test_optional_description_and_invalid_metadata);
  RUN_TEST(test_reserved_duplicate_and_high_permissions);
  RUN_TEST(test_ids_groups_and_strings);
  RUN_TEST(test_update_preserves_permissions);
  RUN_TEST(test_size_and_nesting_rejected);
  RUN_TEST(test_trailing_data_is_rejected);
  RUN_TEST(test_every_catalogue_profile_loads_with_the_firmware_parser);
  return UNITY_END();
}
