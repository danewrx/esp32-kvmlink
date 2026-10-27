#include "http/kvm_api.h"

#include "core/action_log.h"
#include "core/config_store.h"
#include "core/json_util.h"
#include "core/validation.h"
#include "auth/auth.h"
#include "auth/api_key_store.h"
#include "kvm/profiles.h"
#include "kvm/profile_store.h"
#include "kvm/manifest.h"
#include "net/catalog_client.h"
#include <ArduinoJson.h>
#include <uri/UriBraces.h>

static WebServer *web = nullptr;

static void sendJson(int status, const String &body) {
  web->sendHeader("Cache-Control", "no-store");
  web->send(status, "application/json; charset=utf-8", body);
}

static void appendProfile(String &out, const KvmProfile &profile) {
  out += "{\"id\":\"";
  appendJsonEscaped(out, profile.id);
  out += "\",\"name\":\"";
  appendJsonEscaped(out, profile.name);
  out += "\",\"brand\":\"";
  appendJsonEscaped(out, profile.brand ? profile.brand : "");
  out += "\",\"model\":\"";
  appendJsonEscaped(out, profile.model ? profile.model : profile.name);
  out += "\",\"image\":\"";
  appendJsonEscaped(out, profile.image ? profile.image : "");
  out += "\",\"brandLogo\":\"";
  appendJsonEscaped(out, profile.brandLogo ? profile.brandLogo : "");
  out += "\",\"author\":\"";
  appendJsonEscaped(out, profile.author ? profile.author : "Unknown");
  out += "\",\"description\":\"";
  appendJsonEscaped(out, profile.description ? profile.description : "");
  out += "\",\"version\":\"";
  appendJsonEscaped(out, profile.version ? profile.version : "");
  out += '"';
  out += ",\"builtin\":";
  out += !strcmp(profile.id, kvmProfileAt(0).id) ? "true" : "false";
  out += ",\"canRemove\":";
  out += strcmp(profile.id, kvmProfileAt(0).id) && strcmp(profile.id, kvmProfile().id) ? "true" : "false";
  out += ",\"removeConfirm\":\"";
  String confirmation = "Uninstall " + String(profile.name) + "? All API keys created for this KVM will be permanently revoked. Reinstalling it will require new keys.";
  appendJsonEscaped(out, confirmation.c_str());
  out += '"';
  out += "}";
}

static String stateJson() {
  String body = "{\"active\":";
  appendProfile(body, kvmProfile());
  body += ",\"profiles\":[";
  for (size_t i = 0; i < kvmProfileCount(); i++) {
    if (i) body += ',';
    appendProfile(body, kvmProfileAt(i));
  }
  body += "],\"storageReady\":";
  body += kvmStoreReady() ? "true" : "false";
  body += ",\"profileSlots\":{\"used\":" + String((unsigned)kvmProfileCount());
  body += ",\"max\":" + String((unsigned)KVM_MAX_PROFILES);
  body += ",\"message\":\"" + String((unsigned)kvmProfileCount()) + " of " + String((unsigned)KVM_MAX_PROFILES) + " profile slots in use";
  body += "\",\"help\":\"Includes the built-in recovery profile.\"}";
  body += ",\"maxManifestBytes\":" + String((unsigned)KVM_MANIFEST_MAX_BYTES) + "}";
  return body;
}

static void handleGet() {
  int denied = authorise(*web, 0);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }
  sendJson(200, stateJson());
}

static void handleSelect() {
  const uint32_t startMs = millis();
  Principal who;
  int denied = authoriseSession(*web, &who);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }

  String id = web->arg("profile");
  id.trim();
  if (!kvmProfileById(id.c_str())) {
    sendJson(404, jsonError("no such KVM"));
    return;
  }

  String client = web->client().remoteIP().toString();
  if (id != kvmProfile().id) {
    String previous = kvmProfile().id;
    kvmSelectProfile(id.c_str());
    if (!configSetKvmProfile(id)) {
      kvmSelectProfile(previous.c_str());
      sendJson(500, jsonError("the choice could not be saved"));
      return;
    }
    Serial.printf("API %s: %s switched the KVM to %s\n", client.c_str(), who.user.c_str(), id.c_str());
    logAdd(client.c_str(), "kvm:select", 200, millis() - startMs, who.user.c_str(), LogWho::User);
  }
  sendJson(200, stateJson());
}

static bool requireSession(Principal *who = nullptr) {
  int denied = authoriseSession(*web, who);
  if (!denied) return true;
  sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
  return false;
}

static void handleCatalogSource() {
  Principal who;
  if (!requireSession(&who)) return;
  const uint32_t start = millis();
  bool reset = web->method() == HTTP_DELETE;
  bool changed = web->method() != HTTP_GET;
  if (changed) {
    String url = web->arg("url");
    if (!reset && !catalogUrlNormalize(url)) {
      sendJson(400, jsonError("invalid catalogue URL", "Enter a valid HTTP or HTTPS URL for the catalogue directory or index.json."));
      return;
    }
    if (!(reset ? configClearCatalogUrl() : configSetCatalogUrl(url))) {
      sendJson(500, jsonError("catalogue source not saved", "The catalogue source could not be saved."));
      return;
    }
    logAdd(web->client().remoteIP().toString().c_str(), "catalog:source", 200, millis() - start,
           who.user.c_str(), LogWho::User);
  }
  JsonDocument doc;
  doc["url"] = catalogBaseUrl();
  doc["defaultUrl"] = KVM_CATALOG_BASE_URL;
  doc["help"] = "Use the HTTP or HTTPS URL of the directory containing index.json, or index.json itself.";
  doc["warning"] = "Only use a catalogue source you trust or host yourself. We recommend leaving the default source unchanged unless you know what you're doing.";
  if (changed) doc["message"] = reset ? "Default catalogue source restored." : "Catalogue source saved.";
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

static void handleCatalogue() {
  if (!requireSession()) return;
  String index, message;
  if (!catalogFetch(index, message)) {
    sendJson(502, jsonError("catalogue unavailable", message.c_str()));
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, index)) {
    sendJson(503, jsonError("catalogue unavailable", "There is not enough memory to open the catalogue."));
    return;
  }
  for (JsonObject entry : doc["profiles"].as<JsonArray>()) {
    const char *id = entry["id"];
    const KvmProfile *profile = kvmProfileById(id);
    KvmVersion installedVersion = kvmStoredVersion(id);
    KvmVersion availableVersion;
    if (!parseKvmVersion(entry["profileVersion"], availableVersion)) {
      sendJson(502, jsonError("catalogue unavailable", "A catalogue profile version is invalid."));
      return;
    }
    bool builtin = !strcmp(id, kvmProfileAt(0).id);
    bool installed = profile != nullptr;
    entry["installed"] = installed;
    entry["builtin"] = builtin;
    entry["installedVersion"] = profile ? profile->version : nullptr;
    bool update = installed && !builtin && availableVersion > installedVersion;
    bool full = !installed && kvmProfileCount() >= KVM_MAX_PROFILES;
    bool active = !strcmp(id, kvmProfile().id);
    bool canInstall = kvmStoreReady() && !builtin && (!installed || update) && !active && !full;
    entry["canInstall"] = canInstall;
    entry["updateAvailable"] = update;
    entry["canUpdate"] = update && canInstall;
    char version[24];
    formatKvmVersion(availableVersion, version);
    entry["updateSummary"] = update ? String("Update available: v") + version : String();
    entry["installLabel"] = builtin ? "Built in" : update ? "Update" : installed ? "Installed" : "Install";
    entry["notice"] = !kvmStoreReady() ? "Profile storage is unavailable."
                      : update && active ? "Select another KVM before updating this profile."
                      : full && !builtin ? "Remove an unused profile to make room."
                      : "";
    for (const char *key : {"image", "brandLogo"}) {
      String url = catalogAssetUrl(entry[key] | "");
      entry[key] = url;
    }
    entry.remove("manifest");
    entry.remove("sha256");
  }
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

static void sendInstallResult(bool ok, const String &message, const Principal &who, uint32_t start) {
  if (ok)
    logAdd(web->client().remoteIP().toString().c_str(), "kvm:install", 200, millis() - start, who.user.c_str(),
           LogWho::User);
  if (!ok) {
    sendJson(400, jsonError("profile install failed", message.c_str()));
    return;
  }
  JsonDocument doc;
  doc["message"] = message;
  doc["ok"] = true;
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

static void handleInstall() {
  Principal who;
  if (!requireSession(&who)) return;
  uint32_t start = millis();
  String message;
  bool ok = catalogInstall(web->arg("profile"), message);
  sendInstallResult(ok, message, who, start);
}

static void handleImport() {
  Principal who;
  if (!requireSession(&who)) return;
  uint32_t start = millis();
  String manifest = web->arg("manifest"), message;
  bool ok = kvmStoreInstall(manifest.c_str(), manifest.length(), message);
  sendInstallResult(ok, message, who, start);
}

static void handleRemove() {
  Principal who;
  if (!requireSession(&who)) return;
  String message;
  String id = web->pathArg(0);
  if (!kvmStoreCanRemove(id.c_str(), message)) {
    sendJson(400, jsonError("profile removal failed", message.c_str()));
    return;
  }
  // Revoke persistently before removal so reinstalling cannot revive an old key.
  if (!apiKeyRevokeForKvm(id.c_str())) {
    sendJson(500, jsonError("key revocation failed", "Some API keys could not be revoked. The profile is still installed. Retry the uninstall."));
    return;
  }
  if (!kvmStoreRemove(id.c_str(), message)) {
    sendJson(400, jsonError("profile removal failed", "The profile could not be removed. Its API keys have been revoked. Retry the uninstall."));
    return;
  }
  logAdd(web->client().remoteIP().toString().c_str(), "kvm:remove", 200, 0, who.user.c_str(), LogWho::User);
  JsonDocument doc;
  doc["message"] = "Profile removed and its API keys revoked.";
  doc["ok"] = true;
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

void kvmApiRegister(WebServer &server) {
  web = &server;
  server.on("/api/kvm/catalog", HTTP_GET, handleCatalogue);
  server.on("/api/kvm/catalog/source", HTTP_GET, handleCatalogSource);
  server.on("/api/kvm/catalog/source", HTTP_PUT, handleCatalogSource);
  server.on("/api/kvm/catalog/source", HTTP_DELETE, handleCatalogSource);
  server.on("/api/kvm/install", HTTP_POST, handleInstall);
  server.on("/api/kvm/import", HTTP_POST, handleImport);
  server.on(UriBraces("/api/kvm/profiles/{}"), HTTP_DELETE, handleRemove);
  server.on("/api/kvm", HTTP_GET, handleGet);
  server.on("/api/kvm", HTTP_PUT, handleSelect);
}
