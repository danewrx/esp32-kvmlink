#include "web_ui.h"

#include <Arduino.h>
#include <WiFi.h>
#include <uri/UriBraces.h>
#include "action_log.h"
#include "action_runner.h"
#include "actions.h"
#include "auth.h"
#include "kvm_keyboard.h"
#include "provisioning.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

#define EMBEDDED(name) \
  extern "C" const uint8_t _binary_web_##name##_start[]; \
  extern "C" const uint8_t _binary_web_##name##_end[]

EMBEDDED(index_html);
EMBEDDED(style_css);
EMBEDDED(app_js);
EMBEDDED(htmx_min_js);

struct Asset {
  const char *path;
  const char *contentType;
  const uint8_t *start;
  const uint8_t *end;
  const char *cacheControl;
};

static const Asset ASSETS[] = {
  {"/",                   "text/html; charset=utf-8",       _binary_web_index_html_start,  _binary_web_index_html_end,  "no-cache"},
  {"/assets/style.css",   "text/css; charset=utf-8",        _binary_web_style_css_start,   _binary_web_style_css_end,   "no-cache"},
  {"/assets/app.js",      "text/javascript; charset=utf-8", _binary_web_app_js_start,      _binary_web_app_js_end,      "no-cache"},
  {"/assets/htmx.min.js", "text/javascript; charset=utf-8", _binary_web_htmx_min_js_start, _binary_web_htmx_min_js_end, "public, max-age=86400"},
};

static const size_t LOG_ROWS = 30;

static WebServer *web = nullptr;

static void serveAsset(const Asset &asset) {
  if (strcmp(asset.path, "/") == 0 && provisioningActive()) {
    web->sendHeader("Location", "/setup");
    web->send(303);
    return;
  }
  web->sendHeader("Cache-Control", asset.cacheControl);
  web->sendHeader("X-Content-Type-Options", "nosniff");
  web->sendHeader("Referrer-Policy", "no-referrer");
  web->sendHeader("Content-Security-Policy",
                  "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                  "base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  web->send_P(200, asset.contentType, (PGM_P)asset.start, asset.end - asset.start);
}

// Every dynamic string goes through here: log entries hold client-controlled text.
static void appendHtml(String &out, const char *s) {
  for (; *s; s++) {
    switch (*s) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += *s;
    }
  }
}

static void sendFragment(int status, const String &html) {
  web->sendHeader("Cache-Control", "no-store");
  web->sendHeader("X-Content-Type-Options", "nosniff");
  web->send(status, "text/html; charset=utf-8", html);
}

static String formatUptime(uint32_t seconds) {
  uint32_t d = seconds / 86400, h = seconds / 3600 % 24, m = seconds / 60 % 60;
  if (d) return String(d) + "d " + h + "h " + m + "m";
  if (h) return String(h) + "h " + m + "m";
  return String(m) + "m " + String(seconds % 60) + "s";
}

static void handleHealthFragment() {
  bool keyboard = keyboardMounted();
  String html = keyboard ? "<dl class=\"status\" data-keyboard=\"on\">" : "<dl class=\"status\" data-keyboard=\"off\">";
  html += keyboard ? "<div><dt>Keyboard</dt><dd class=\"ok\">connected</dd></div>"
                   : "<div><dt>Keyboard</dt><dd class=\"err\">not connected</dd></div>";
  html += "<div><dt>Address</dt><dd>";
  appendHtml(html, WiFi.localIP().toString().c_str());
  html += "</dd></div><div><dt>Signal</dt><dd>" + String(WiFi.RSSI()) + " dBm</dd></div>";
  html += "<div><dt>Uptime</dt><dd>" + formatUptime(millis() / 1000) + "</dd></div>";
  html += "<div><dt>Version</dt><dd>";
  appendHtml(html, FW_VERSION);
  html += "</dd></div></dl>";
  sendFragment(200, html);
}

static void appendLastRun(String &html, const char *id) {
  LogEntry e;
  if (!logLastSuccess(id, e)) return;
  html += "<small>last ";
  if (e.lastEpoch) {
    char utc[12];
    struct tm tm;
    gmtime_r(&e.lastEpoch, &tm);
    strftime(utc, sizeof(utc), "%H:%M:%S", &tm);
    html += "<time data-fmt=\"time\" data-epoch=\"" + String((unsigned long)e.lastEpoch) + "\">" + utc + " UTC</time>";
  } else {
    html += "up " + formatUptime(e.uptimeMs / 1000);
  }
  html += "</small>";
}

static void handleActionsFragment() {
  int denied = authorise(*web, 0);
  if (denied) {
    web->send(denied);
    return;
  }

  String html;
  const char *done[16];
  size_t doneCount = 0;

  for (size_t i = 0; i < actionCount(); i++) {
    const char *group = actionAt(i).group;
    bool seen = false;
    for (size_t g = 0; g < doneCount; g++) seen |= strcmp(done[g], group) == 0;
    if (seen) continue;
    done[doneCount++] = group;

    html += "<section class=\"group\"><h3>";
    appendHtml(html, group);
    html += "</h3><div class=\"buttons\">";
    for (size_t j = i; j < actionCount(); j++) {
      const Action &a = actionAt(j);
      if (strcmp(a.group, group) != 0) continue;
      html += "<button type=\"button\" hx-post=\"/ui/action/";
      appendHtml(html, a.id);
      html += "\" hx-target=\"#result\" hx-swap=\"innerHTML\" hx-disabled-elt=\"#actions button\"";
      if (a.confirm) {
        html += " hx-confirm=\"";
        appendHtml(html, a.confirm);
        html += "\"";
      }
      html += ">";
      appendHtml(html, a.label);
      appendLastRun(html, a.id);
      html += "</button>";
    }
    html += "</div></section>";
  }
  sendFragment(200, html);
}

static void handleActionRun() {
  const uint32_t startMs = millis();
  String id = web->pathArg(0);
  String client = web->client().remoteIP().toString();

  Principal who = authenticate(*web);
  if (!who.authenticated) {
    recordUnauthorised(client, startMs);
    web->send(401);
    return;
  }

  const Action *action = nullptr;
  int status = runRequestedAction(id, client, startMs, who, action);

  String html;
  if (status == 200) {
    html = "<span class=\"ok\">Sent: ";
    appendHtml(html, action->label);
    html += "</span>";
  } else if (status == 404) {
    html = "<span class=\"err\">Unknown action</span>";
  } else if (status == 403) {
    html = "<span class=\"err\">Your account is not allowed to do that</span>";
  } else {
    html = "<span class=\"err\">Keyboard not connected</span>";
  }
  web->sendHeader("HX-Trigger", "actionDone");
  sendFragment(status, html);
}

static const char *statusText(uint16_t status) {
  switch (status) {
    case 200: return "ok";
    case 401: return "unauthorised";
    case 403: return "forbidden";
    case 404: return "unknown action";
    case 503: return "keyboard not connected";
    default:  return "error";
  }
}

static void handleLogFragment() {
  int denied = authorise(*web, SCOPE_LOG_READ, nullptr, false);
  if (denied) {
    web->send(denied);
    return;
  }

  if (!logCount()) {
    sendFragment(200, "<p class=\"muted\">No activity yet.</p>");
    return;
  }

  String html = "<table><thead><tr><th>Time</th><th>Client</th><th>Who</th><th>Action</th><th>Result</th><th>Took</th></tr></thead><tbody>";
  LogEntry e;
  for (size_t i = 0; i < LOG_ROWS && logGet(i, e); i++) {
    html += "<tr class=\"s" + String(e.status) + "\"><td>";
    if (e.lastEpoch) {
      char utc[24];
      struct tm tm;
      gmtime_r(&e.lastEpoch, &tm);
      strftime(utc, sizeof(utc), "%Y-%m-%d %H:%M:%S", &tm);
      html += "<time data-epoch=\"" + String((unsigned long)e.lastEpoch) + "\">" + utc + " UTC</time>";
    } else {
      html += "up " + formatUptime(e.uptimeMs / 1000);
    }
    html += "</td><td>";
    appendHtml(html, e.client);
    html += "</td><td>";
    if (e.whoKind == LogWho::Key) html += "key: ";
    else if (e.whoKind == LogWho::Attempt) html += "<span class=\"muted\">tried:</span> ";
    if (e.whoKind == LogWho::None || !e.who[0]) html += "-"; else appendHtml(html, e.who);
    html += "</td><td>";
    if (e.action[0]) appendHtml(html, e.action); else html += "-";
    html += "</td><td>" + String(e.status) + " ";
    html += statusText(e.status);
    if (e.count > 1) html += " &times;" + String(e.count);
    html += "</td><td>" + String(e.durationMs) + " ms</td></tr>";
  }
  html += "</tbody></table>";
  sendFragment(200, html);
}

void webUiRegister(WebServer &server) {
  web = &server;
  for (const Asset &asset : ASSETS) {
    server.on(asset.path, HTTP_GET, [&asset]() { serveAsset(asset); });
  }
  server.on("/ui/health", HTTP_GET, handleHealthFragment);
  server.on("/ui/actions", HTTP_GET, handleActionsFragment);
  server.on("/ui/log", HTTP_GET, handleLogFragment);
  server.on(UriBraces("/ui/action/{}"), HTTP_POST, handleActionRun);
}
