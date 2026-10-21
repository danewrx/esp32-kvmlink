#include "api_server.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <uri/UriBraces.h>
#include "auth_api.h"
#include "user_store.h"
#include "action_log.h"
#include "action_runner.h"
#include "actions.h"
#include "auth.h"
#include "kvm_keyboard.h"
#include "provisioning.h"
#include "web_ui.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

static WebServer server(HTTP_PORT);

// Non-ASCII bytes pass through untouched so UTF-8 labels stay UTF-8.
static void appendJsonEscaped(String &out, const char *s) {
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c < 0x20) {
      char buf[7];
      snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
      out += buf;
    } else {
      out += c;
    }
  }
}

static void sendJson(int status, const String &body) {
  server.send(status, "application/json; charset=utf-8", body);
}

static void handleHealth() {
  String body = "{\"ok\":true,\"keyboard\":";
  body += keyboardMounted() ? "true" : "false";
  body += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
  body += ",\"rssi\":" + String(WiFi.RSSI());
  body += ",\"uptime\":" + String((unsigned long)(millis() / 1000));
  body += ",\"version\":\"";
  appendJsonEscaped(body, FW_VERSION);
  body += "\"}";
  sendJson(200, body);
}

static void handleActions() {
  String body = "[";
  for (size_t i = 0; i < actionCount(); i++) {
    const Action &a = actionAt(i);
    if (i) body += ',';
    body += "{\"id\":\"";
    appendJsonEscaped(body, a.id);
    body += "\",\"label\":\"";
    appendJsonEscaped(body, a.label);
    body += "\",\"group\":\"";
    appendJsonEscaped(body, a.group);
    body += "\"}";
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
    sendJson(401, "{\"error\":\"unauthorised\"}");
    return;
  }

  const Action *action = nullptr;
  int status = runRequestedAction(id, client, startMs, who, action);

  String body;
  if (status == 200) {
    body = "{\"ok\":true,\"action\":\"";
    appendJsonEscaped(body, action->id);
    body += "\"}";
  } else if (status == 404) {
    body = "{\"error\":\"unknown action ";
    appendJsonEscaped(body, id.c_str());
    body += "\"}";
  } else if (status == 403) {
    body = "{\"error\":\"forbidden\"}";
  } else {
    body = "{\"error\":\"keyboard not connected\"}";
  }
  sendJson(status, body);
}

static void handleLog() {
  int denied = authorise(server, SCOPE_LOG_READ);
  if (denied) {
    sendJson(denied, denied == 401 ? "{\"error\":\"unauthorised\"}" : "{\"error\":\"forbidden\"}");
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
    body += "\",\"status\":" + String(e.status);
    body += ",\"ms\":" + String(e.durationMs) + "}";
  }
  body += "]}";
  sendJson(200, body);
}

static void handleNotFound() {
  if (provisioningHandleNotFound(server)) return;
  sendJson(404, "{\"error\":\"not found\"}");
}

void apiSetup() {
  static const char *collected[] = {"Authorization"};
  server.collectHeaders(collected, 1);
  if (userCount() == 0) Serial.println("WARNING: no admin account yet, nobody can sign in");
  webUiRegister(server);
  authRegister(server);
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
