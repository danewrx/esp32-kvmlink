#include "keys_ui.h"

#include <uri/UriBraces.h>
#include "action_log.h"
#include "actions.h"
#include "api_key_store.h"
#include "auth.h"
#include "clock_util.h"
#include "html_escape.h"
#include "scopes.h"

static WebServer *web = nullptr;

static void sendFragment(int status, const String &html, const char *trigger = nullptr) {
  web->sendHeader("Cache-Control", "no-store");
  web->sendHeader("X-Content-Type-Options", "nosniff");
  if (trigger) web->sendHeader("HX-Trigger", trigger);
  web->send(status, "text/html; charset=utf-8", html);
}

static void sendMessage(int status, const char *cssClass, const char *text, const char *trigger = nullptr) {
  String html = String("<p class=\"") + cssClass + "\">";
  appendHtmlEscaped(html, text);
  html += "</p>";
  sendFragment(status, html, trigger);
}

static bool requireSession(Principal &who) {
  int denied = authoriseSession(*web, &who);
  if (!denied) return true;
  web->send(denied);
  return false;
}

static void appendTime(String &html, uint32_t epoch, const char *format) {
  char text[24];
  struct tm tm;
  time_t t = epoch;
  gmtime_r(&t, &tm);
  strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &tm);
  html += String("<time data-fmt=\"") + format + "\" data-epoch=\"" + String((unsigned long)epoch) + "\">" + text + " UTC</time>";
}

static String describeAccess(uint32_t mask) {
  String out;
  if ((mask & SCOPES_ACTIONS_ALL) == SCOPES_ACTIONS_ALL) {
    out = "All actions";
  } else {
    for (size_t g = 0; g < scopeGroupCount(); g++) {
      const ScopeGroup &group = scopeGroup(g);
      uint32_t part = mask & group.mask;
      if (!part) continue;
      if (out.length()) out += ", ";
      out += group.label;
      if (part != group.mask) out += " (" + String(__builtin_popcount(part)) + " of " + String(__builtin_popcount(group.mask)) + ")";
    }
  }
  if (mask & SCOPE_LOG_READ) {
    if (out.length()) out += ", ";
    out += "Read log";
  }
  return out;
}

static void handleList() {
  Principal who;
  if (!requireSession(who)) return;

  time_t now = clockNow();
  size_t count = apiKeyCount();
  String html = "<p class=\"muted\">" + String((unsigned)count) + " of " + String((unsigned)MAX_API_KEYS) + " keys in use.</p>";
  if (!now) {
    html += "<p class=\"err\">The board's clock is not set yet, so keys with an expiry cannot be created or used until it is.</p>";
  }
  if (!count) {
    html += "<p class=\"muted\">No API keys yet.</p>";
    sendFragment(200, html);
    return;
  }

  html += "<table><thead><tr><th>Name</th><th>Access</th><th>Created</th><th>Expires</th><th>Last used</th><th></th></tr></thead><tbody>";
  ApiKeyInfo k;
  for (size_t i = 0; apiKeyAt(i, k); i++) {
    html += "<tr><td>";
    appendHtmlEscaped(html, k.name);
    html += "</td><td>";
    appendHtmlEscaped(html, describeAccess(k.scopes).c_str());
    html += "</td><td>";
    if (k.created) appendTime(html, k.created, "date"); else html += "-";
    html += "</td><td>";
    if (!k.expires) html += "<span class=\"warn\">Never</span>";
    else if (now && (uint32_t)now >= k.expires) html += "<span class=\"err\">Expired</span>";
    else appendTime(html, k.expires, "date");
    html += "</td><td>";
    if (k.lastUsed) appendTime(html, k.lastUsed, "datetime"); else html += "<span class=\"muted\">not since restart</span>";
    html += "</td><td><button type=\"button\" class=\"danger\" hx-delete=\"/ui/keys/";
    appendHtmlEscaped(html, k.id);
    html += "\" hx-target=\"#keys-result\" hx-swap=\"innerHTML\" hx-confirm=\"Revoke &quot;";
    appendHtmlEscaped(html, k.name);
    html += "&quot;? Anything using it will stop working.\">Revoke</button></td></tr>";
  }
  html += "</tbody></table>";
  sendFragment(200, html);
}

static void handleForm() {
  Principal who;
  if (!requireSession(who)) return;

  bool clockSet = clockNow() != 0;
  String html = "<form id=\"key-form\" hx-post=\"/ui/keys\" hx-target=\"#keys-result\" hx-swap=\"innerHTML\" hx-disabled-elt=\"find button[type=submit]\">"
                "<h3>New key</h3>"
                "<label for=\"key-name\">Name</label>"
                "<input id=\"key-name\" name=\"name\" maxlength=\"64\" autocomplete=\"off\" placeholder=\"for example: rofi menu\" required>"
                "<label for=\"key-expiry\">Expiration</label><select id=\"key-expiry\" name=\"expiry\">";
  if (clockSet) {
    html += "<option value=\"7\">7 days</option><option value=\"30\" selected>30 days</option><option value=\"60\">60 days</option>"
            "<option value=\"90\">90 days</option><option value=\"custom\">Custom</option><option value=\"never\">No expiration</option>";
  } else {
    html += "<option value=\"never\" selected>No expiration (the clock is not set)</option>";
  }
  html += "</select>"
          "<input id=\"key-custom-days\" name=\"custom_days\" type=\"number\" min=\"1\" max=\"3650\" placeholder=\"Days (1 to 3650)\" hidden>"
          "<p id=\"key-never-warning\" class=\"warn\" hidden>A key that never expires stays valid until you revoke it.</p>"
          "<fieldset class=\"scopes\"><legend>Scopes</legend>"
          "<label><input type=\"checkbox\" id=\"scope-all\"> <strong>All actions</strong> <code>actions</code></label>";

  for (size_t g = 0; g < scopeGroupCount(); g++) {
    const ScopeGroup &group = scopeGroup(g);
    html += "<fieldset class=\"scope-group\"><label><input type=\"checkbox\" class=\"scope-parent\" data-group=\"";
    appendHtmlEscaped(html, group.name);
    html += "\"> <strong>";
    appendHtmlEscaped(html, group.label);
    html += "</strong> <code>";
    appendHtmlEscaped(html, group.name);
    html += "</code></label>";
    for (size_t i = 0; i < actionCount(); i++) {
      const Action &a = actionAt(i);
      uint32_t bit = scopeForAction(a);
      if (!(group.mask & bit)) continue;
      html += "<label class=\"scope-child\"><input type=\"checkbox\" name=\"scope\" value=\"";
      appendHtmlEscaped(html, scopeName(bit));
      html += "\" data-parent=\"";
      appendHtmlEscaped(html, group.name);
      html += "\"> ";
      appendHtmlEscaped(html, a.label);
      html += " <code>";
      appendHtmlEscaped(html, scopeName(bit));
      html += "</code></label>";
    }
    html += "</fieldset>";
  }
  html += "<label><input type=\"checkbox\" name=\"scope\" value=\"log:read\"> <strong>Read the action log</strong> <code>log:read</code></label>"
          "</fieldset>"
          "<button type=\"submit\">Generate key</button></form>";
  sendFragment(200, html);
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
    sendMessage(400, "err", "The name must be 1 to 32 characters.");
    return;
  }

  String choice = web->arg("expiry");
  uint32_t days = 0;
  if (choice != "never") {
    String text = choice == "custom" ? web->arg("custom_days") : choice;
    if (!allDigits(text) || text.length() > 4 || (uint32_t)text.toInt() < 1 || (uint32_t)text.toInt() > MAX_KEY_EXPIRY_DAYS) {
      sendMessage(400, "err", "Choose an expiration, or enter a number of days from 1 to 3650.");
      return;
    }
    days = text.toInt();
  }

  String list;
  for (int i = 0; i < web->args(); i++) {
    if (web->argName(i) != "scope") continue;
    if (list.length()) list += ',';
    list += web->arg(i);
  }
  uint32_t scopes = 0;
  String bad;
  if (!scopesFromNames(list, scopes, bad)) {
    sendMessage(400, "err", bad.length() ? "One of the scopes is not recognised." : "Choose at least one scope.");
    return;
  }

  String key;
  ApiKeyInfo info;
  switch (apiKeyCreate(name, who.user, scopes, days, key, info)) {
    case KeyCreate::Ok:
      break;
    case KeyCreate::Full:
      sendMessage(409, "err", "The key limit has been reached. Revoke a key first.");
      return;
    case KeyCreate::ClockNotSet:
      sendMessage(409, "err", "The board's clock is not set yet, so a key with an expiry cannot be created. Choose no expiration, or try again once the board is online.");
      return;
    case KeyCreate::SaveFailed:
      sendMessage(500, "err", "The key could not be saved.");
      return;
    default:
      sendMessage(400, "err", "That key request is not valid.");
      return;
  }

  String client = web->client().remoteIP().toString();
  Serial.printf("API %s: %s created key \"%s\" (%s)\n", client.c_str(), who.user.c_str(), info.name, info.id);
  logAdd(client.c_str(), "key:create", 201, millis() - startMs, who.user.c_str(), LogWho::User);

  String html = "<div class=\"new-key\" role=\"status\"><p><strong>Copy your new key now. It will not be shown again.</strong></p>"
                "<div class=\"key-row\"><input id=\"new-key-value\" type=\"text\" readonly aria-label=\"New API key\" value=\"";
  appendHtmlEscaped(html, key.c_str());
  html += "\"><button type=\"button\" data-copy=\"new-key-value\">Copy</button></div>"
          "<p class=\"muted\">Key &quot;";
  appendHtmlEscaped(html, info.name);
  html += "&quot;. Send it as <code>Authorization: Bearer &lt;key&gt;</code>.</p></div>";
  sendFragment(201, html, "{\"keysChanged\":\"\",\"keyCreated\":\"\"}");
}

static void handleRevoke() {
  const uint32_t startMs = millis();
  Principal who;
  if (!requireSession(who)) return;

  String id = web->pathArg(0);
  if (!apiKeyRevoke(id)) {
    sendMessage(404, "err", "That key no longer exists.", "keysChanged");
    return;
  }

  String client = web->client().remoteIP().toString();
  Serial.printf("API %s: %s revoked key %s\n", client.c_str(), who.user.c_str(), id.c_str());
  logAdd(client.c_str(), "key:revoke", 200, millis() - startMs, who.user.c_str(), LogWho::User);
  sendMessage(200, "ok", "Key revoked.", "keysChanged");
}

void keysUiRegister(WebServer &server) {
  web = &server;
  server.on("/ui/keys/list", HTTP_GET, handleList);
  server.on("/ui/keys/form", HTTP_GET, handleForm);
  server.on("/ui/keys", HTTP_POST, handleCreate);
  server.on(UriBraces("/ui/keys/{}"), HTTP_DELETE, handleRevoke);
}
