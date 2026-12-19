#include "net/firmware_update.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <time.h>

#include "auth/user_store.h"
#include "core/config_store.h"
#include "core/crypto_util.h"
#include "kvm/profile_store.h"
#include "kvm/version.h"
#include "net/certificates/catalog_ca.h"
#include "net/provisioning.h"
#include "ota_config.h"

// Defer Arduino's automatic acceptance until startup finished
extern "C" bool verifyRollbackLater() { return true; }

namespace {
constexpr char Target[] = "esp32-s3-devkitc-1";
constexpr char ManifestAsset[] = "kvmlink-esp32-s3-devkitc-1-update.json";
constexpr char ImageAsset[] = "kvmlink-esp32-s3-devkitc-1.bin";
constexpr char Storage[] = "kvm_ota";
constexpr uint32_t AutomaticInterval = 6UL * 60 * 60 * 1000;
constexpr uint32_t DownloadTimeout = 15UL * 60 * 1000;
constexpr uint32_t StallTimeout = 30000;
constexpr unsigned MaxFailedResumes = 5;
constexpr uint32_t VerifyTimeout = 60000;
constexpr size_t MaxManifest = 1536;

struct Release {
  char version[24] = {};
  size_t bytes = 0;
  uint8_t digest[SHA256_LEN] = {};
};

SemaphoreHandle_t mutex;
TaskHandle_t worker;
FirmwareJob pendingJob;
Release available;
String lastAttempt;
String message;
const char *state = "idle";
bool automatic = false;
bool busy = false;
bool automaticJob = false;
bool pendingVerification = false;
uint32_t verifySince;
uint32_t nextCheck;
uint32_t restartAt;
bool restartQueued = false;
unsigned progress;

class Lock {
 public:
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

bool ready() {
  return configHasWifi() && WiFi.status() == WL_CONNECTED && !provisioningActive() &&
         time(nullptr) >= 1700000000 && userCount() > 0 && kvmStoreReady();
}

bool validSource(const String &url) {
  return url.startsWith("https://github.com/") || url.startsWith("https://release-assets.githubusercontent.com/") ||
         url.startsWith("https://objects.githubusercontent.com/");
}

// `offset` > 0 asks for the rest of the file from that byte (HTTP Range) and requires a 206 reply.
bool openDownload(const String &source, WiFiClientSecure &client, HTTPClient &http, size_t offset = 0) {
  String url = source;
  client.setCACert(CATALOG_CA);
  client.setHandshakeTimeout(6);
  http.setConnectTimeout(4000);
  http.setTimeout(5000);
  http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  for (unsigned redirect = 0; redirect <= 4; redirect++) {
    if (url.length() > 4096 || !validSource(url) || !http.begin(client, url)) return false;
    if (offset) http.addHeader("Range", "bytes=" + String((unsigned long)offset) + "-");
    int status = http.GET();
    if (status == (offset ? HTTP_CODE_PARTIAL_CONTENT : HTTP_CODE_OK)) return true;
    String location = http.getLocation();
    http.end();
    if ((status != 301 && status != 302 && status != 303 && status != 307 && status != 308) || !location.length()) return false;
    if (location.startsWith("/") && !location.startsWith("//")) {
      int path = url.indexOf('/', 8);
      url = url.substring(0, path) + location;
    } else {
      url = location;
    }
  }
  return false;
}

bool decode(JsonVariantConst value, uint8_t *output, size_t limit, size_t &length) {
  if (!value.is<const char *>()) return false;
  JsonString input = value.as<JsonString>();
  return mbedtls_base64_decode(output, limit, &length, reinterpret_cast<const uint8_t *>(input.c_str()), input.size()) == 0 && length > 0;
}

bool verifyManifest(const String &envelope, Release &release, KvmVersion &version) {
  JsonDocument doc;
  if (deserializeJson(doc, envelope, DeserializationOption::NestingLimit(2))) return false;
  uint8_t payload[512], signature[80];
  size_t bytes, signatureBytes;
  if (!decode(doc["payload"], payload, sizeof(payload), bytes) || !decode(doc["signature"], signature, sizeof(signature), signatureBytes)) return false;
  uint8_t digest[SHA256_LEN];
  sha256(payload, bytes, digest);
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  bool valid = mbedtls_pk_parse_public_key(&key, reinterpret_cast<const uint8_t *>(OTA_PUBLIC_KEY), sizeof(OTA_PUBLIC_KEY)) == 0 &&
               mbedtls_pk_can_do(&key, MBEDTLS_PK_ECDSA) && mbedtls_pk_get_bitlen(&key) == 256 &&
               mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, sizeof(digest), signature, signatureBytes) == 0;
  mbedtls_pk_free(&key);
  if (!valid) return false;

  if (deserializeJson(doc, static_cast<const uint8_t *>(payload), bytes, DeserializationOption::NestingLimit(2)) ||
      !doc["schemaVersion"].is<unsigned>() || doc["schemaVersion"].as<unsigned>() != 1 ||
      strcmp(doc["target"] | "", Target) || !doc["version"].is<const char *>() ||
      !parseKvmVersion(doc["version"], version) || !doc["bytes"].is<unsigned>() ||
      !fromHex(doc["sha256"] | "", release.digest, sizeof(release.digest))) return false;
  release.bytes = doc["bytes"].as<unsigned>();
  const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
  if (!slot || !release.bytes || release.bytes > slot->size) return false;
  formatKvmVersion(version, release.version);
  return true;
}

String repositoryUrl() { return String("https://github.com/") + OTA_REPO + "/releases/"; }

bool findRelease(Release &release, bool &newer) {
  WiFiClientSecure client;
  HTTPClient http;
  if (!openDownload(repositoryUrl() + "latest/download/" + ManifestAsset, client, http)) return false;
  int length = http.getSize();
  if (length <= 0 || length > (int)MaxManifest) return false;
  WiFiClient *stream = http.getStreamPtr();
  if (!stream) return false;
  String envelope;
  if (!envelope.reserve(length)) return false;
  uint32_t started = millis();
  while (envelope.length() < (size_t)length) {
    if (millis() - started >= 12000 || !http.connected()) return false;
    uint8_t buffer[256];
    int waiting = stream->available();
    if (waiting <= 0) { delay(10); continue; }
    size_t want = min(sizeof(buffer), (size_t)length - envelope.length());
    int count = stream->read(buffer, min(want, (size_t)waiting));
    if (count <= 0) { delay(1); continue; }
    if (!envelope.concat(reinterpret_cast<const char *>(buffer), count)) return false;
  }
  KvmVersion candidate, current;
  JsonDocument installed;
  installed.set(OTA_VERSION);
  if (!verifyManifest(envelope, release, candidate) || !parseKvmVersion(installed.as<JsonVariantConst>(), current)) return false;
  newer = candidate > current;
  return true;
}

bool saveAttempt(const char *version) {
  Preferences prefs;
  if (!prefs.begin(Storage, false)) return false;
  bool saved = prefs.putString("attempt", version) == strlen(version);
  prefs.end();
  return saved;
}

bool install(const Release &release) {
  const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
  if (!slot || release.bytes > slot->size) return false;
  const String url = repositoryUrl() + "download/v" + release.version + "/" + ImageAsset;

  esp_ota_handle_t handle;
  if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) {
    Serial.println("OTA: could not prepare the update partition");
    return false;
  }
  mbedtls_sha256_context hash;
  mbedtls_sha256_init(&hash);
  bool ok = mbedtls_sha256_starts_ret(&hash, 0) == 0;
  uint8_t buffer[2048];
  size_t received = 0;
  unsigned failedResumes = 0;
  const uint32_t started = millis();
  while (ok && received < release.bytes) {
    if (millis() - started >= DownloadTimeout) {
      Serial.printf("OTA: download timed out at %u of %u bytes\n", (unsigned)received, (unsigned)release.bytes);
      ok = false;
      break;
    }
    const size_t before = received;
    WiFiClientSecure client;
    HTTPClient http;
    WiFiClient *stream = nullptr;
    if (openDownload(url, client, http, received) && http.getSize() == (int)(release.bytes - received)) {
      stream = http.getStreamPtr();
    } else {
      Serial.printf("OTA: could not open the image from byte %u\n", (unsigned)received);
    }
    uint32_t lastData = millis();
    while (ok && stream && received < release.bytes) {
      uint32_t now = millis();
      if (now - lastData >= StallTimeout || now - started >= DownloadTimeout) break;
      size_t want = min(sizeof(buffer), release.bytes - received);
      int waiting = stream->available();
      if (waiting <= 0) {
        if (!http.connected()) break;
        delay(10);
        continue;
      }
      int count = stream->read(buffer, min(want, (size_t)waiting));
      if (count <= 0) { delay(1); continue; }
      ok = mbedtls_sha256_update_ret(&hash, buffer, count) == 0 && esp_ota_write(handle, buffer, count) == ESP_OK;
      if (!ok) Serial.println("OTA: could not write the update partition");
      received += count;
      lastData = millis();
      {
        Lock lock;
        progress = received * 100 / release.bytes;
      }
      delay(1);
    }
    http.end();
    if (!ok || received >= release.bytes) break;
    failedResumes = received > before ? 0 : failedResumes + 1;
    Serial.printf("OTA: download interrupted at %u of %u bytes, resuming\n", (unsigned)received, (unsigned)release.bytes);
    if (failedResumes >= MaxFailedResumes) {
      Serial.println("OTA: giving up after repeated attempts without progress");
      ok = false;
      break;
    }
    delay(2000);
  }
  uint8_t digest[SHA256_LEN];
  ok = ok && received == release.bytes && mbedtls_sha256_finish_ret(&hash, digest) == 0;
  if (ok && !constantTimeEqual(digest, release.digest, sizeof(digest))) {
    Serial.println("OTA: image checksum does not match the signed manifest");
    ok = false;
  }
  mbedtls_sha256_free(&hash);
  if (!ok) {
    esp_ota_abort(handle);
    return false;
  }
  if (esp_ota_end(handle) != ESP_OK || !saveAttempt(release.version)) {
    Serial.println("OTA: could not finalise the update");
    return false;
  }
  {
    Lock lock;
    lastAttempt = release.version;
  }
  return esp_ota_set_boot_partition(slot) == ESP_OK;
}

void finish(const char *phase, const char *detail) {
  Lock lock;
  state = phase;
  message = detail;
  busy = false;
}

void runWorker(void *) {
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    FirmwareJob job;
    bool unattended;
    Release release;
    {
      Lock lock;
      job = pendingJob;
      unattended = automaticJob;
      release = available;
    }
    if (job == FirmwareJob::Check) {
      bool newer;
      if (!findRelease(release, newer)) {
        finish("error", "The release could not be downloaded or verified.");
        continue;
      }
      bool doInstall;
      {
        Lock lock;
        available = newer ? release : Release{};
        doInstall = newer && unattended && automatic && lastAttempt != release.version;
        if (doInstall) state = "installing";
      }
      if (!doInstall) {
        if (!newer) finish("current", "The board is up to date.");
        else finish("available", "Verified firmware is available.");
        continue;
      }
    }
    if (!install(release)) {
      finish("error", "The update could not be verified or installed. The board is still running its current firmware.");
      continue;
    }
    {
      Lock lock;
      state = "restarting";
      message = "Update verified. The board is restarting.";
      restartAt = millis() + 3000;
      restartQueued = true;
    }
  }
}

void queue(FirmwareJob job, bool unattended) {
  busy = true;
  pendingJob = job;
  automaticJob = unattended;
  state = job == FirmwareJob::Check ? "checking" : "installing";
  message = "";
  progress = 0;
  if (job == FirmwareJob::Check) available = Release{};
  xTaskNotifyGive(worker);
}
}  // namespace

void firmwareUpdateSetup() {
  const esp_partition_t *running = esp_ota_get_running_partition();
  esp_ota_img_states_t bootState;
  pendingVerification = esp_ota_get_state_partition(running, &bootState) == ESP_OK && bootState == ESP_OTA_IMG_PENDING_VERIFY;
  verifySince = millis();
  mutex = xSemaphoreCreateMutex();
  if (!mutex || !OTA_REPO[0]) return;
  Preferences prefs;
  if (prefs.begin(Storage, true)) {
    automatic = prefs.getBool("auto", false);
    lastAttempt = prefs.getString("attempt", "");
    prefs.end();
  }
  if (lastAttempt.length() && lastAttempt != OTA_VERSION && esp_ota_get_last_invalid_partition()) {
    state = "error";
    message = "The board returned to its previous firmware after an update failed its startup checks.";
  }
  nextCheck = millis() + 60000 + esp_random() % 60000;
  xTaskCreate(runWorker, "firmware-update", 12288, nullptr, 1, &worker);
}

void firmwareUpdateLoop() {
  if (pendingVerification) {
    if (WiFi.status() == WL_CONNECTED && !provisioningActive() && userCount() > 0 && kvmStoreReady()) {
      if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) pendingVerification = false;
    }
    if (pendingVerification && millis() - verifySince >= VerifyTimeout) {
      Serial.println("OTA: startup checks failed, rolling back");
      esp_ota_mark_app_invalid_rollback_and_reboot();
      ESP.restart();
    }
  }
  if (!worker || pendingVerification) return;
  bool restart;
  {
    Lock lock;
    uint32_t now = millis();
    restart = restartQueued && (int32_t)(now - restartAt) >= 0;
    if (automatic && !busy && (int32_t)(now - nextCheck) >= 0 && ready()) {
      nextCheck = now + AutomaticInterval + esp_random() % 600000;
      queue(FirmwareJob::Check, true);
    }
  }
  if (restart) ESP.restart();
}

void firmwareUpdateStatus(String &json) {
  JsonDocument doc;
  doc["configured"] = worker != nullptr;
  doc["currentVersion"] = OTA_VERSION[0] ? OTA_VERSION : FW_VERSION;
  if (worker) {
    Lock lock;
    doc["automatic"] = automatic;
    doc["state"] = state;
    doc["availableVersion"] = available.version;
    doc["progress"] = progress;
    doc["message"] = message;
  } else {
    doc["automatic"] = false;
    doc["state"] = "disabled";
    doc["availableVersion"] = "";
    doc["progress"] = 0;
    doc["message"] = "This firmware build has no update source or verification key configured.";
  }
  serializeJson(doc, json);
}

bool firmwareUpdateStart(FirmwareJob job, const String &version, String &error) {
  if (!worker) { error = "Firmware updates are not configured."; return false; }
  Lock lock;
  if (busy || pendingVerification) { error = "A firmware update is already in progress."; return false; }
  if (!ready()) { error = "Connect to Wi-Fi and wait for network time and device storage before updating."; return false; }
  if (job == FirmwareJob::Install && (!available.bytes || version != available.version)) {
    error = "Check for updates and select the verified version before installing.";
    return false;
  }
  queue(job, false);
  return true;
}

bool firmwareUpdateSetAutomatic(bool enabled, String &error) {
  if (!worker) { error = "Firmware updates are not configured."; return false; }
  Lock lock;
  if (busy) { error = "Wait for the current firmware operation to finish."; return false; }
  if (enabled == automatic) return true;
  Preferences prefs;
  if (!prefs.begin(Storage, false)) { error = "The update preference could not be saved."; return false; }
  bool saved = prefs.putBool("auto", enabled) == 1;
  prefs.end();
  if (!saved) { error = "The update preference could not be saved."; return false; }
  automatic = enabled;
  nextCheck = millis() + 60000 + esp_random() % 60000;
  return true;
}

void firmwareUpdateClearAutomatic() {
  if (!mutex) return;
  Lock lock;
  automatic = false;
  Preferences prefs;
  if (prefs.begin(Storage, false)) {
    if (prefs.isKey("auto") && !prefs.remove("auto")) Serial.println("OTA: could not clear the automatic update preference");
    prefs.end();
  }
}
