#include "api_server.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <uri/UriBraces.h>
#include "config_store.h"
#include "action_log.h"
#include "actions.h"
#include "kvm_keyboard.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

static WebServer server(API_PORT);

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
    body += "\"}";
  }
  body += ']';
  sendJson(200, body);
}

static bool constantTimeEquals(const String &given, const String &expected) {
  uint8_t diff = given.length() != expected.length();
  for (size_t i = 0; i < expected.length(); i++) {
    char g = i < given.length() ? given[i] : 0;
    diff |= g ^ expected[i];
  }
  return diff == 0;
}

static bool isAuthorised() {
  const String &token = configApiToken();
  if (token.isEmpty()) return false;
  return constantTimeEquals(server.header("Authorization"), String("Bearer ") + token);
}

static void handleAction() {
  const uint32_t startMs = millis();
  String id = server.pathArg(0);
  String client = server.client().remoteIP().toString();

  if (!isAuthorised()) {
    Serial.printf("API %s: unauthorised\n", client.c_str());
    sendJson(401, "{\"error\":\"unauthorised\"}");
    // The id is unauthenticated input, so it is not logged; this also lets repeats coalesce.
    logAdd(client.c_str(), "", 401, millis() - startMs);
    return;
  }

  const Action *action = findAction(id.c_str());
  if (!action) {
    Serial.printf("API %s: unknown action '%s'\n", client.c_str(), id.c_str());
    String body = "{\"error\":\"unknown action ";
    appendJsonEscaped(body, id.c_str());
    body += "\"}";
    sendJson(404, body);
    logAdd(client.c_str(), id.c_str(), 404, millis() - startMs);
    return;
  }

  // Respond only after the keys have been typed.
  if (!runAction(*action)) {
    Serial.printf("API %s: %s failed, keyboard not connected\n", client.c_str(), action->id);
    sendJson(503, "{\"error\":\"keyboard not connected\"}");
    logAdd(client.c_str(), action->id, 503, millis() - startMs);
    return;
  }

  Serial.printf("API %s: %s\n", client.c_str(), action->id);
  String body = "{\"ok\":true,\"action\":\"";
  appendJsonEscaped(body, action->id);
  body += "\"}";
  sendJson(200, body);
  logAdd(client.c_str(), action->id, 200, millis() - startMs);
}

static void handleLog() {
  if (!isAuthorised()) {
    sendJson(401, "{\"error\":\"unauthorised\"}");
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
  sendJson(404, "{\"error\":\"not found\"}");
}

void apiSetup() {
  static const char *collected[] = {"Authorization"};
  server.collectHeaders(collected, 1);
  if (configApiToken().isEmpty()) {
    Serial.println("WARNING: no API token set, authenticated requests will be rejected");
  } else if (configApiToken().startsWith("output-of")) {
    Serial.println("WARNING: API_TOKEN is still the example placeholder");
  }
  server.on("/health", HTTP_GET, handleHealth);
  server.on("/actions", HTTP_GET, handleActions);
  server.on(UriBraces("/action/{}"), HTTP_POST, handleAction);
  server.on("/log", HTTP_GET, handleLog);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.printf("HTTP API listening on port %u\n", API_PORT);
}

void apiLoop() {
  server.handleClient();
}
