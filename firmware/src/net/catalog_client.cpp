#include "net/catalog_client.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include <memory>
#include <esp_task_wdt.h>
#include "core/crypto_util.h"
#include "core/config_store.h"
#include "kvm/manifest.h"
#include "kvm/profile_store.h"
#include "net/certificates/catalog_ca.h"

static bool safePath(const char *path) {
  if (!path || !*path || *path == '/' || strstr(path, "..")) return false;
  for (const char *p = path; *p; p++) {
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '/' || *p == '-' ||
          *p == '_' || *p == '.'))
      return false;
  }
  return true;
}

String catalogBaseUrl() {
  return configCatalogUrl().length() ? configCatalogUrl() : String(KVM_CATALOG_BASE_URL);
}

String catalogAssetUrl(const char *relative) {
  return safePath(relative) ? catalogBaseUrl() + relative : String();
}

class DownloadBuffer : public Stream {
 public:
  DownloadBuffer(size_t limit) : maximum(limit) { data.reserve(limit); }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t *bytes, size_t size) override {
    esp_task_wdt_reset();
    if (data.length() + size > maximum || millis() - started > 12000) return 0;
    return data.concat((const char *)bytes, size) ? size : 0;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  String data;

 private:
  size_t maximum;
  uint32_t started = millis();
};

static bool download(const char *path, size_t maximum, String &data, String &message) {
  String url = catalogAssetUrl(path);
  bool secure = url.startsWith("https://");
  bool supported = secure || url.startsWith("http://");
  if (!supported) {
    message = "The catalogue URL is invalid.";
    return false;
  }
  WiFiClientSecure secureClient;
  WiFiClient *client = &secureClient;
  WiFiClient localClient;
  if (!secure) client = &localClient;
  if (secure) {
    if (time(nullptr) < 1700000000) {
      message = "The board is waiting for network time before it can verify the catalogue's HTTPS certificate.";
      return false;
    }
    secureClient.setCACert(CATALOG_CA);
    secureClient.setHandshakeTimeout(6);
  }
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(5000);
  http.useHTTP10(true);
  if (!http.begin(*client, url)) {
    message = "The catalogue connection could not be opened.";
    return false;
  }
  esp_task_wdt_reset();
  int status = http.GET();
  esp_task_wdt_reset();
  if (status != 200 || http.getSize() > (int)maximum) {
    http.end();
    message = "The catalogue could not be downloaded. Installed profiles still work offline.";
    return false;
  }
  DownloadBuffer buffer(maximum);
  int length = http.writeToStream(&buffer);
  http.end();
  if (length <= 0 || (size_t)length != buffer.data.length()) {
    message = "The catalogue download was incomplete or exceeded its size limit.";
    return false;
  }
  data = std::move(buffer.data);
  return true;
}

static bool parseIndex(const String &json, JsonDocument &doc, String &message) {
  if (deserializeJson(doc, json, DeserializationOption::NestingLimit(5)) || (!doc["schemaVersion"].is<unsigned>() || doc["schemaVersion"].as<unsigned>() != 1) ||
      !doc["profiles"].is<JsonArray>() || doc["profiles"].size() > 128) {
    message = "The catalogue format is not supported by this firmware.";
    return false;
  }
  for (JsonObjectConst entry : doc["profiles"].as<JsonArrayConst>()) {
    const char *path = entry["manifest"] | "";
    const char *id = entry["id"] | "";
    const char *digest = entry["sha256"] | "";
    uint8_t hash[SHA256_LEN];
    KvmVersion version;
    if (!*id || strlen(id) > KVM_ID_MAX || !safePath(path) || !fromHex(digest, hash, sizeof(hash)) ||
        !parseKvmVersion(entry["profileVersion"], version) || !entry["bytes"].is<unsigned>() ||
        entry["bytes"].as<unsigned>() > KVM_MANIFEST_MAX_BYTES) {
      message = "A catalogue entry is invalid.";
      return false;
    }
  }
  return true;
}

bool catalogFetch(String &json, String &message) {
  if (!download("index.json", 65536, json, message)) return false;
  JsonDocument doc;
  return parseIndex(json, doc, message);
}

bool catalogInstall(const String &id, String &message) {
  String json;
  if (!catalogFetch(json, message)) return false;
  JsonDocument doc;
  if (!parseIndex(json, doc, message)) return false;
  for (JsonObjectConst entry : doc["profiles"].as<JsonArrayConst>()) {
    if (id != (entry["id"] | "")) continue;
    String manifest;
    if (!download(entry["manifest"], KVM_MANIFEST_MAX_BYTES, manifest, message)) return false;
    uint8_t digest[SHA256_LEN];
    sha256((const uint8_t *)manifest.c_str(), manifest.length(), digest);
    if (manifest.length() != entry["bytes"].as<unsigned>() || toHex(digest, sizeof(digest)) != (entry["sha256"] | "")) {
      message = "The profile does not match the catalogue checksum. Nothing was installed.";
      return false;
    }
    auto profile = std::unique_ptr<KvmManifest>(new KvmManifest());
    const char *error;
    if (!profile->parse(manifest.c_str(), manifest.length(), error)) {
      message = error;
      return false;
    }
    KvmVersion version;
    if (!parseKvmVersion(entry["profileVersion"], version) || id != profile->profile().id || profile->version() != version) {
      message = "The downloaded profile identity does not match the catalogue.";
      return false;
    }
    profile.reset();
    return kvmStoreInstall(manifest.c_str(), manifest.length(), message);
  }
  message = "This KVM is not in the catalogue.";
  return false;
}
