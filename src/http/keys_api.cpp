#include "http/keys_api.h"

#include <uri/UriBraces.h>
#include "core/action_log.h"
#include "auth/api_key_store.h"
#include "auth/auth.h"
#include "core/clock_util.h"
#include "core/json_util.h"
#include "auth/scopes.h"
#include "kvm/actions.h"
#include "kvm/profiles.h"

static WebServer *web = nullptr;

static void sendJson(int status, const String &body) {
  web->sendHeader("Cache-Control", "no-store");
  web->send(status, "application/json; charset=utf-8", body);
}

static void sendError(int status, const char *message) {
  sendJson(status, jsonError(message));
}

static bool requireSession(Principal &who) {
  int denied = authoriseSession(*web, &who);
  if (!denied) return true;
  sendError(denied, denied == 401 ? "unauthorised" : "forbidden");
  return false;
}

static const unsigned EXPIRY_PRESET_DAYS[] = {7, 30, 60, 90};
static const unsigned EXPIRY_DEFAULT_DAYS = 30;

static String describeAccess(uint64_t mask) {
  String out;
  if ((mask & scopeActionsAll()) == scopeActionsAll()) {
    out = "All actions";
  } else {
    for (size_t g = 0; g < scopeGroupCount(); g++) {
      const ScopeGroup &group = scopeGroup(g);
      uint64_t part = mask & group.mask;
      if (!part) continue;
      if (out.length()) out += ", ";
      out += group.label;
      if (part != group.mask) out += " (" + String(__builtin_popcountll(part)) + " of " + String(__builtin_popcountll(group.mask)) + ")";
    }
  }
  if (mask & SCOPE_LOG_READ) {
    if (out.length()) out += ", ";
    out += "Read log";
  }
  return out;
}

static void appendExpiryJson(String &out, bool clockSet) {
  const char *never = "{\"id\":\"never\",\"label\":\"No expiration\",\"days\":0,\"warning\":\"A key that never expires stays valid until you revoke it.\"}";
  if (!clockSet) {
    out += "{\"default\":\"never\",\"options\":[{\"id\":\"never\",\"label\":\"No expiration (the clock is not set)\",\"days\":0,"
           "\"warning\":\"A key that never expires stays valid until you revoke it.\"}]}";
    return;
  }
  out += "{\"default\":\"" + String(EXPIRY_DEFAULT_DAYS) + "\",\"options\":[";
  for (unsigned days : EXPIRY_PRESET_DAYS) {
    out += "{\"id\":\"" + String(days) + "\",\"label\":\"" + String(days) + " days\",\"days\":" + String(days) + "},";
  }
  out += "{\"id\":\"custom\",\"label\":\"Custom\",\"custom\":true,\"placeholder\":\"Days (1 to " + String((unsigned long)MAX_KEY_EXPIRY_DAYS) + ")\"},";
  out += never;
  out += "]}";
}

static bool madeForThisKvm(const ApiKeyInfo &k) {
  return strcmp(k.kvm, kvmProfile().id) == 0;
}

static String kvmNameOf(const char *id) {
  const KvmProfile *profile = kvmProfileById(id);
  return profile ? String(profile->name) : String(id);
}

static void appendKeyJson(String &out, const ApiKeyInfo &k) {
  out += "{\"id\":\"";
  out += k.id;
  out += "\",\"name\":\"";
  appendJsonEscaped(out, k.name);
  out += "\",\"owner\":\"";
  appendJsonEscaped(out, k.owner);
  out += "\",\"scopes\":[";
  if (madeForThisKvm(k)) appendScopeNamesJson(out, k.scopes);  // the bits mean other actions on another KVM
  out += "],\"access\":\"";
  if (madeForThisKvm(k)) appendJsonEscaped(out, describeAccess(k.scopes).c_str());
  else appendJsonEscaped(out, ("Made for " + kvmNameOf(k.kvm) + ", which is not selected").c_str());
  out += "\",\"kvm\":\"";
  appendJsonEscaped(out, k.kvm);
  out += "\",\"kvmName\":\"";
  appendJsonEscaped(out, kvmNameOf(k.kvm).c_str());
  out += "\",\"active\":";
  out += madeForThisKvm(k) ? "true" : "false";
  out += ",\"created\":" + String((unsigned long)k.created);
  out += ",\"expires\":" + String((unsigned long)k.expires);
  out += ",\"lastUsed\":" + String((unsigned long)k.lastUsed);
  time_t now = clockNow();
  bool expired = k.expires && now && (uint32_t)now >= k.expires;
  out += ",\"expired\":";
  out += expired ? "true" : "false";
  out += "}";
}

static void handleList() {
  Principal who;
  if (!requireSession(who)) return;

  String body = "{\"max\":" + String((unsigned)MAX_API_KEYS) + ",\"clockSet\":";
  bool clockSet = clockNow() != 0;
  body += clockSet ? "true" : "false";
  if (!clockSet) body += ",\"notice\":\"The board's clock is not set yet, so keys with an expiry cannot be created or used until it is.\"";
  body += ",\"expiry\":";
  appendExpiryJson(body, clockSet);
  body += ",\"keys\":[";
  ApiKeyInfo k;
  for (size_t i = 0; apiKeyAt(i, k); i++) {
    if (i) body += ',';
    appendKeyJson(body, k);
  }
  body += "]}";
  sendJson(200, body);
}

static bool allDigits(const String &s) {
  if (s.isEmpty()) return false;
  for (size_t i = 0; i < s.length(); i++) {
    if (!isdigit((unsigned char)s[i])) return false;
  }
  return true;
}

static void handleCreate() {
  const uint32_t startMs = millis();
  Principal who;
  if (!requireSession(who)) return;

  String name = web->arg("name");
  name.trim();
  if (!apiKeyNameValid(name)) {
    sendError(400, "the name must be 1 to 32 characters");
    return;
  }

  uint64_t scopes = 0;
  String bad;
  if (!scopesFromNames(web->arg("scopes"), scopes, bad)) {
    if (bad.length()) {
      String message = "unknown scope: " + bad;
      sendError(400, message.c_str());
    } else {
      sendError(400, "choose at least one scope");
    }
    return;
  }

  uint32_t days = 0;
  String daysArg = web->arg("expires_in_days");
  if (daysArg.length()) {
    if (!allDigits(daysArg) || daysArg.length() > 5 || (uint32_t)daysArg.toInt() > MAX_KEY_EXPIRY_DAYS) {
      sendError(400, "the expiry must be a whole number of days, from 0 (never) to 3650");
      return;
    }
    days = daysArg.toInt();
  }

  String key;
  ApiKeyInfo info;
  switch (apiKeyCreate(name, who.user, scopes, days, key, info)) {
    case KeyCreate::Ok:
      break;
    case KeyCreate::Full:
      sendError(409, "the key limit has been reached; revoke a key first");
      return;
    case KeyCreate::ClockNotSet:
      sendError(409, "the board's clock is not set yet, so a key with an expiry cannot be created; create one that never expires, or try again once the board is online");
      return;
    case KeyCreate::SaveFailed:
      sendError(500, "the key could not be saved");
      return;
    default:
      sendError(400, "invalid key request");
      return;
  }

  Serial.printf("API %s: %s created key \"%s\" (%s)\n", web->client().remoteIP().toString().c_str(), who.user.c_str(),
                info.name, info.id);
  logAdd(web->client().remoteIP().toString().c_str(), "key:create", 201, millis() - startMs, who.user.c_str(), LogWho::User);

  String body = "{\"key\":\"" + key + "\",\"info\":";
  appendKeyJson(body, info);
  body += "}";
  sendJson(201, body);
}

static void handleRevoke() {
  const uint32_t startMs = millis();
  Principal who;
  if (!requireSession(who)) return;

  String id = web->pathArg(0);
  if (!apiKeyRevoke(id)) {
    sendError(404, "no such key");
    return;
  }
  Serial.printf("API %s: %s revoked key %s\n", web->client().remoteIP().toString().c_str(), who.user.c_str(), id.c_str());
  logAdd(web->client().remoteIP().toString().c_str(), "key:revoke", 200, millis() - startMs, who.user.c_str(), LogWho::User);
  web->sendHeader("Cache-Control", "no-store");
  web->send(204);
}

static void handleScopes() {
  Principal who;
  if (!requireSession(who)) return;

  String body = "{\"groups\":[";
  for (size_t g = 0; g < scopeGroupCount(); g++) {
    const ScopeGroup &group = scopeGroup(g);
    if (g) body += ',';
    body += "{\"scope\":\"";
    appendJsonEscaped(body, group.name);
    body += "\",\"label\":\"";
    appendJsonEscaped(body, group.label);
    body += "\",\"actions\":[";
    bool first = true;
    for (size_t i = 0; i < actionCount(); i++) {
      const Action &a = actionAt(i);
      uint64_t bit = a.scope;
      if (!(group.mask & bit)) continue;
      if (!first) body += ',';
      first = false;
      body += "{\"scope\":\"";
      appendJsonEscaped(body, scopeName(bit));
      body += "\",\"id\":\"";
      appendJsonEscaped(body, a.id);
      body += "\",\"label\":\"";
      appendJsonEscaped(body, a.label);
      body += "\"}";
    }
    body += "]}";
  }
  body += "],\"all\":\"actions\",\"allLabel\":\"All actions\",\"log\":\"log:read\",\"logLabel\":\"Read the action log\"}";
  sendJson(200, body);
}

void keysRegister(WebServer &server) {
  web = &server;
  server.on("/api/keys", HTTP_GET, handleList);
  server.on("/api/keys", HTTP_POST, handleCreate);
  server.on(UriBraces("/api/keys/{}"), HTTP_DELETE, handleRevoke);
  server.on("/api/scopes", HTTP_GET, handleScopes);
}
