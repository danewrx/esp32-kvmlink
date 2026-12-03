#include "http/api_server.h"
#include "http/firmware_api.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <uri/UriBraces.h>
#include "http/auth_api.h"
#include "core/config.h"
#include "core/json_util.h"
#include "http/keys_api.h"
#include "http/kvm_api.h"
#include "kvm/profiles.h"
#include "auth/user_store.h"
#include "core/action_log.h"
#include "http/action_runner.h"
#include "kvm/actions.h"
#include "auth/auth.h"
#include "kvm/driver.h"
#include "net/provisioning.h"
#include "http/web_ui.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

static WebServer server(HTTP_PORT);

// Non-ASCII bytes pass through untouched so UTF-8 labels stay UTF-8.
static void sendJson(int status, const String &body) {
  server.send(status, "application/json; charset=utf-8", body);
}

static void handleHealth() {
  String body = "{\"ok\":true,\"keyboard\":";
  body += kvmReady() ? "true" : "false";
  body += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  body += ",\"rssi\":" + String(WiFi.RSSI());
  body += ",\"uptime\":" + String((unsigned long)(millis() / 1000));
  body += ",\"version\":\"";
  appendJsonEscaped(body, FW_VERSION);
  body += "\",\"kvm\":{\"id\":\"";
  appendJsonEscaped(body, kvmProfile().id);
  body += "\",\"name\":\"";
  appendJsonEscaped(body, kvmProfile().name);
  body += "\"}}";
  sendJson(200, body);
}

static void handleActions() {
  Principal who = authenticate(server, false);
  const KvmProfile *profile = who.profile();
  String body = "[";
  for (size_t i = 0; profile && i < profile->actionCount; i++) {
    const Action &a = profile->actions[i];
    if (i) body += ',';
    body += "{\"id\":\"";
    appendJsonEscaped(body, a.id);
    body += "\",\"label\":\"";
    appendJsonEscaped(body, a.label);
    body += "\",\"group\":\"";
    appendJsonEscaped(body, kvmGroupLabel(*profile, a.group));
    body += "\"";
    if (a.confirm) {
      body += ",\"confirm\":\"";
      appendJsonEscaped(body, a.confirm);
      body += "\"";
    }
    LogEntry last;
    if (who.authenticated && logLastSuccess(a.id, last)) {
      body += ",\"last\":{\"epoch\":" + String((unsigned long)last.lastEpoch);
      body += ",\"uptime\":" + String((unsigned long)(last.uptimeMs / 1000)) + "}";
    }
    body += "}";
  }
  body += ']';
  sendJson(200, body);
}

static void handleAction() {
  const uint32_t startMs = millis();
  String id = server.pathArg(0);
  String client = server.client().remoteIP().toString();

  Principal who = authenticate(server);
  if (!who.authenticated) {
    recordUnauthorised(client, startMs);
    sendJson(401, jsonError("unauthorised"));
    return;
  }

  const Action *action = nullptr;
  int status = runRequestedAction(id, client, startMs, who, action);

  String body;
  if (status == 200) {
    body = "{\"ok\":true,\"action\":\"";
    appendJsonEscaped(body, action->id);
    body += "\",\"message\":\"Sent: ";
    appendJsonEscaped(body, action->label);
    body += "\"}";
  } else if (status == 404) {
    String error = "unknown action " + id;
    body = jsonError(error.c_str(), "Unknown action");
  } else if (status == 403) {
    body = jsonError("forbidden", "Your account is not allowed to do that");
  } else {
    body = jsonError("keyboard not connected", "Keyboard not connected");
  }
  sendJson(status, body);
}

static const char *resultText(uint16_t status) {
  switch (status) {
    case 200: return "ok";
    case 401: return "unauthorised";
    case 403: return "forbidden";
    case 404: return "unknown action";
    case 503: return "keyboard not connected";
    default:  return "error";
  }
}

static void handleLog() {
  int denied = authorise(server, SCOPE_LOG_READ, nullptr, false);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }

  size_t limit = 50;
  if (server.hasArg("limit")) {
    long requested = server.arg("limit").toInt();
    limit = requested < 1 ? 1 : (requested > (long)LOG_CAPACITY ? LOG_CAPACITY : (size_t)requested);
  }

  String body = "{\"total\":" + String((unsigned)logCount()) + ",\"entries\":[";
  LogEntry e;
  for (size_t i = 0; i < limit && logGet(i, e); i++) {
    if (i) body += ',';
    body += "{\"seq\":" + String((unsigned long)e.seq);
    body += ",\"count\":" + String(e.count);
    body += ",\"first\":" + String((unsigned long)e.firstEpoch);
    body += ",\"last\":" + String((unsigned long)e.lastEpoch);
    body += ",\"uptime\":" + String((unsigned long)(e.uptimeMs / 1000));
    body += ",\"client\":\"";
    appendJsonEscaped(body, e.client);
    body += "\",\"action\":\"";
    appendJsonEscaped(body, e.action);
    body += "\",\"who\":\"";
    appendJsonEscaped(body, e.who);
    body += "\",\"whoType\":\"";
    body += e.whoKind == LogWho::User ? "user" : e.whoKind == LogWho::Key ? "key" : e.whoKind == LogWho::Attempt ? "attempt" : "none";
    body += "\",\"status\":" + String(e.status);
    body += ",\"result\":\"";
    body += resultText(e.status);
    body += "\",\"ok\":";
    body += e.status == 200 ? "true" : "false";
    String whoText = "-";
    if (e.whoKind != LogWho::None && e.who[0]) {
      whoText = e.who;
      if (e.whoKind == LogWho::Key) whoText = "key: " + whoText;
      else if (e.whoKind == LogWho::Attempt) whoText = "tried: " + whoText;
    }
    body += ",\"whoText\":\"";
    appendJsonEscaped(body, whoText.c_str());
    body += "\"";
    body += ",\"ms\":" + String(e.durationMs) + "}";
  }
  body += "]}";
  sendJson(200, body);
}

static void handleNotFound() {
  if (provisioningHandleNotFound(server)) return;
  sendJson(404, jsonError("not found"));
}

void apiSetup() {
  static const char *collected[] = {"Authorization", "Accept-Encoding", "If-None-Match"};
  server.collectHeaders(collected, sizeof(collected) / sizeof(collected[0]));
  if (userCount() == 0) Serial.println("WARNING: no admin account yet, nobody can sign in");
  webUiRegister(server);
  authRegister(server);
  firmwareApiRegister(server);
  keysRegister(server);
  kvmApiRegister(server);
  provisioningRegister(server);
  server.on("/health", HTTP_GET, handleHealth);
  server.on("/actions", HTTP_GET, handleActions);
  server.on(UriBraces("/action/{}"), HTTP_POST, handleAction);
  server.on("/log", HTTP_GET, handleLog);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.printf("HTTP server listening on port %u\n", HTTP_PORT);
}

void apiLoop() {
  server.handleClient();
}
