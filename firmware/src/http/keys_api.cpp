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

enum class KeyState : uint8_t { Ready, Expired, Missing, Clock };

static const struct {
  const char *id;
  const char *label;
} KEY_STATES[] = {
  {"ready", "Ready"}, {"expired", "Expired"},
  {"missing", "KVM not installed"}, {"clock", "Clock not set"},
};

static String describeAccess(const KvmProfile &profile, uint64_t mask) {
  String out;
  if ((mask & scopeActionsAll(profile)) == scopeActionsAll(profile)) {
    out = "All actions";
  } else {
    for (size_t g = 0; g < profile.groupCount; g++) {
      const KvmGroup &group = profile.groups[g];
      uint64_t groupMask = 0;
      for (size_t i = 0; i < profile.actionCount; i++) {
        if (!strcmp(profile.actions[i].group, group.id)) groupMask |= profile.actions[i].scope;
      }
      uint64_t part = mask & groupMask;
      if (!part) continue;
      if (out.length()) out += ", ";
      out += group.label;
      if (part != groupMask) out += " (" + String(__builtin_popcountll(part)) + " of " + String(__builtin_popcountll(groupMask)) + ")";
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

static String kvmNameOf(const char *id) {
  const KvmProfile *profile = kvmProfileById(id);
  return profile ? String(profile->name) : String(id);
}

static void appendKeyJson(String &out, const ApiKeyInfo &k) {
  const KvmProfile *profile = kvmProfileById(k.kvm);
  time_t now = clockNow();
  bool expired = k.expires && now && (uint32_t)now >= k.expires;
  KeyState state = KeyState::Ready;
  if (expired) state = KeyState::Expired;
  else if (!profile) state = KeyState::Missing;
  else if (k.expires && !now) state = KeyState::Clock;
  const auto &stateInfo = KEY_STATES[static_cast<size_t>(state)];
  out += "{\"id\":\"";
  out += k.id;
  out += "\",\"name\":\"";
  appendJsonEscaped(out, k.name);
  out += "\",\"owner\":\"";
  appendJsonEscaped(out, k.owner);
  out += "\",\"scopes\":[";
  if (profile) appendScopeNamesJson(*profile, out, k.scopes);
  out += "],\"access\":\"";
  if (profile) appendJsonEscaped(out, describeAccess(*profile, k.scopes).c_str());
  else appendJsonEscaped(out, "Permissions are unavailable until this KVM profile is installed.");
  out += "\",\"kvm\":\"";
  appendJsonEscaped(out, k.kvm);
  out += "\",\"kvmName\":\"";
  appendJsonEscaped(out, kvmNameOf(k.kvm).c_str());
  out += "\",\"active\":";
  out += state == KeyState::Ready ? "true" : "false";
  out += ",\"created\":" + String((unsigned long)k.created);
  out += ",\"expires\":" + String((unsigned long)k.expires);
  out += ",\"lastUsed\":" + String((unsigned long)k.lastUsed);
  out += ",\"expired\":";
  out += expired ? "true" : "false";
  out += ",\"state\":\"" + String(stateInfo.id) + "\",\"stateLabel\":\"" + stateInfo.label + "\"";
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
  body += ",\"states\":[";
  for (size_t i = 0; i < sizeof(KEY_STATES) / sizeof(KEY_STATES[0]); i++) {
    if (i) body += ',';
    body += "{\"id\":\"" + String(KEY_STATES[i].id) + "\",\"label\":\"" + KEY_STATES[i].label + "\"}";
  }
  body += ']';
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

static const KvmProfile *requestedProfile() {
  if (!web->hasArg("kvm")) return &kvmProfile();
  String id = web->arg("kvm");
  const KvmProfile *profile = kvmProfileById(id.c_str());
  if (!profile) sendError(404, "no such KVM");
  return profile;
}

static void handleCreate() {
  const uint32_t startMs = millis();
  Principal who;
  if (!requireSession(who)) return;

  const KvmProfile *profile = requestedProfile();
  if (!profile) return;

  String name = web->arg("name");
  name.trim();
  if (!apiKeyNameValid(name)) {
    sendError(400, "the name must be 1 to 32 characters");
    return;
  }

  uint64_t scopes = 0;
  String bad;
  if (!scopesFromNames(*profile, web->arg("scopes"), scopes, bad)) {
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
  switch (apiKeyCreate(*profile, name, who.user, scopes, days, key, info)) {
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

  const KvmProfile *profile = requestedProfile();
  if (!profile) return;
  String body = "{\"kvm\":\"";
  appendJsonEscaped(body, profile->id);
  body += "\",\"profileHelp\":\"The key uses this KVM's actions and permissions, regardless of the dashboard selection.\",\"profiles\":[";
  for (size_t i = 0; i < kvmProfileCount(); i++) {
    if (i) body += ',';
    body += "{\"id\":\"";
    appendJsonEscaped(body, kvmProfileAt(i).id);
    body += "\",\"name\":\"";
    appendJsonEscaped(body, kvmProfileAt(i).name);
    body += "\"}";
  }
  body += "],\"groups\":[";
  for (size_t g = 0; g < profile->groupCount; g++) {
    const KvmGroup &group = profile->groups[g];
    if (g) body += ',';
    body += "{\"scope\":\"";
    appendJsonEscaped(body, (String("actions:") + group.id).c_str());
    body += "\",\"label\":\"";
    appendJsonEscaped(body, group.label);
    body += "\",\"actions\":[";
    bool first = true;
    for (size_t i = 0; i < profile->actionCount; i++) {
      const Action &a = profile->actions[i];
      if (strcmp(group.id, a.group)) continue;
      if (!first) body += ',';
      first = false;
      body += "{\"scope\":\"";
      appendJsonEscaped(body, (String("actions:") + a.id).c_str());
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
