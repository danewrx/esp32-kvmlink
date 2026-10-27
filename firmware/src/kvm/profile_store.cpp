#include "kvm/profile_store.h"

#include <LittleFS.h>
#include <esp_partition.h>
#include <memory>
#include "kvm/manifest.h"

static std::unique_ptr<KvmManifest> installed[KVM_MAX_PROFILES - 1];
static bool ready = false;
static const char *DIRECTORY = "/profiles";

static String pathFor(const char *id, bool disabled = false) {
  return String(DIRECTORY) + "/" + id + (disabled ? ".disabled" : ".json");
}

static bool readManifest(const String &path, String &json) {
  File file = LittleFS.open(path, "r");
  if (!file || file.size() > KVM_MANIFEST_MAX_BYTES) return false;
  json = file.readString();
  return json.length() == file.size();
}

static int slotFor(const char *id) {
  for (size_t i = 0; i < KVM_MAX_PROFILES - 1; i++) {
    if (installed[i] && !strcmp(installed[i]->profile().id, id)) return (int)i;
  }
  return -1;
}

static bool blankPartition() {
  const esp_partition_t *partition =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "spiffs");
  if (!partition) return false;
  uint8_t bytes[256];
  // Only initialise an entirely erased partition. A failed mount must not erase existing profiles.
  for (size_t offset = 0; offset < partition->size; offset += sizeof(bytes)) {
    if (esp_partition_read(partition, offset, bytes, sizeof(bytes)) != ESP_OK) return false;
    for (uint8_t byte : bytes)
      if (byte != 0xff) return false;
    delay(1);
  }
  return true;
}

void kvmStoreLoad() {
  ready = LittleFS.begin(false);
  if (!ready && blankPartition() && LittleFS.format()) ready = LittleFS.begin(false);
  if (!ready) {
    Serial.println("KVM profiles: filesystem unavailable; using built-in profile");
    return;
  }
  LittleFS.mkdir(DIRECTORY);
  File directory = LittleFS.open(DIRECTORY);
  File file = directory.openNextFile();
  while (file) {
    String path = file.path();
    file.close();
    if (path.endsWith(".json")) {
      String json;
      const char *error = nullptr;
      auto manifest = std::unique_ptr<KvmManifest>(new KvmManifest());
      if (readManifest(path, json) && manifest->parse(json.c_str(), json.length(), error) &&
          path == pathFor(manifest->profile().id) && !kvmProfileById(manifest->profile().id)) {
        for (auto &slot : installed) {
          if (!slot && kvmRegisterProfile(&manifest->profile())) {
            slot = std::move(manifest);
            break;
          }
        }
      } else {
        Serial.printf("KVM profiles: ignoring %s (%s)\n", path.c_str(), error ? error : "invalid or duplicate profile");
      }
    }
    file = directory.openNextFile();
  }
}

bool kvmStoreReady() { return ready; }
KvmVersion kvmStoredVersion(const char *id) {
  int slot = slotFor(id);
  return slot < 0 ? 0 : installed[slot]->version();
}

bool kvmStoreInstall(const char *json, size_t size, String &message) {
  if (!ready) {
    message = "Profile storage is unavailable. The built-in KVM remains available.";
    return false;
  }
  const char *error = nullptr;
  auto manifest = std::unique_ptr<KvmManifest>(new KvmManifest());
  if (!manifest->parse(json, size, error)) {
    message = error;
    return false;
  }
  const char *id = manifest->profile().id;
  if (!strcmp(id, kvmProfileAt(0).id)) {
    message = "The built-in recovery profile cannot be replaced.";
    return false;
  }
  int slot = slotFor(id);
  if (slot >= 0 && !strcmp(id, kvmProfile().id)) {
    message = "Select another KVM before updating the active profile.";
    return false;
  }
  if (slot < 0 && kvmProfileCount() >= KVM_MAX_PROFILES) {
    message = "Profile storage is full. Remove an unused profile first.";
    return false;
  }
  int target = slot;
  if (target < 0) {
    for (size_t i = 0; i < KVM_MAX_PROFILES - 1; i++)
      if (!installed[i]) {
        target = (int)i;
        break;
      }
  }
  if (target < 0) {
    message = "Profile storage is full. Remove an unused profile first.";
    return false;
  }
  String previous;
  String oldPath = pathFor(id);
  if (!LittleFS.exists(oldPath)) oldPath = pathFor(id, true);
  if (LittleFS.exists(oldPath)) {
    auto old = std::unique_ptr<KvmManifest>(new KvmManifest());
    if (!readManifest(oldPath, previous) || !old->parse(previous.c_str(), previous.length(), error)) {
      message = "The previous profile cannot be read. It has been left unchanged.";
      return false;
    }
    if (manifest->version() < old->version() || (manifest->version() == old->version() &&
                                                 (previous.length() != size || memcmp(previous.c_str(), json, size)))) {
      message = "Install a newer profile version. Existing versions cannot change contents.";
      return false;
    }
    if (!manifest->compatibleWith(old->profile(), error)) {
      message = error;
      return false;
    }
  }
  String finalPath = pathFor(id);
  String temporary = finalPath + ".new";
  File file = LittleFS.open(temporary, "w");
  bool written = file && file.write((const uint8_t *)json, size) == size;
  file.flush();
  file.close();
  if (!written || !LittleFS.rename(temporary, finalPath)) {
    LittleFS.remove(temporary);
    message = "The profile could not be saved. The previous version is unchanged.";
    return false;
  }
  bool registered = slot >= 0 ? kvmReplaceProfile(&manifest->profile()) : kvmRegisterProfile(&manifest->profile());
  if (!registered) {
    message = "The profile could not be registered.";
    return false;
  }
  if (slot < 0) LittleFS.remove(pathFor(id, true));
  installed[target] = std::move(manifest);
  message = slot >= 0 ? "Profile updated." : "Profile installed. Select it when you are ready to use it.";
  return true;
}

bool kvmStoreCanRemove(const char *id, String &message) {
  if (slotFor(id) < 0) {
    message = "Only downloaded profiles can be removed.";
    return false;
  }
  if (!strcmp(kvmProfile().id, id)) {
    message = "Select another KVM before removing this profile.";
    return false;
  }
  return true;
}

bool kvmStoreRemove(const char *id, String &message) {
  if (!kvmStoreCanRemove(id, message)) return false;
  int slot = slotFor(id);
  // Retain permission history to enforce compatibility when reinstalling a profile.
  if (!LittleFS.rename(pathFor(id), pathFor(id, true))) {
    message = "The profile could not be removed.";
    return false;
  }
  kvmUnregisterProfile(id);
  installed[slot].reset();
  message = "Profile removed.";
  return true;
}

void kvmStoreReset() {
  if (!ready) return;
  File directory = LittleFS.open(DIRECTORY);
  File file = directory.openNextFile();
  while (file) {
    String path = file.path();
    file.close();
    LittleFS.remove(path);
    file = directory.openNextFile();
  }
}
