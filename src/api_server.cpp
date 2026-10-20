#include "api_server.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <uri/UriBraces.h>
#include "config.h"
#include "actions.h"
#include "kvm_keyboard.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

static WebServer server(API_PORT);

// Appends `s` to `out` as a JSON string body (without the surrounding quotes).
// Non-ASCII bytes pass through untouched, so UTF-8 labels stay UTF-8.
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

// Compares in time independent of where the strings first differ.
static bool constantTimeEquals(const String &given, const String &expected) {
  uint8_t diff = given.length() != expected.length();
  for (size_t i = 0; i < expected.length(); i++) {
    char g = i < given.length() ? given[i] : 0;
    diff |= g ^ expected[i];
  }
  return diff == 0;
}

static bool isAuthorised() {
  static const String expected = String("Bearer ") + API_TOKEN;
  return constantTimeEquals(server.header("Authorization"), expected);
}

static void handleAction() {
  String id = server.pathArg(0);
  String client = server.client().remoteIP().toString();

  if (!isAuthorised()) {
    Serial.printf("API %s: unauthorised\n", client.c_str());
    sendJson(401, "{\"error\":\"unauthorised\"}");
    return;
  }

  const Action *action = findAction(id.c_str());
  if (!action) {
    Serial.printf("API %s: unknown action '%s'\n", client.c_str(), id.c_str());
    String body = "{\"error\":\"unknown action ";
    appendJsonEscaped(body, id.c_str());
    body += "\"}";
    sendJson(404, body);
    return;
  }

  // Respond only after keys have been typed.
  if (!runAction(*action)) {
    Serial.printf("API %s: %s failed, keyboard not connected\n", client.c_str(), action->id);
    sendJson(503, "{\"error\":\"keyboard not connected\"}");
    return;
  }

  Serial.printf("API %s: %s\n", client.c_str(), action->id);
  String body = "{\"ok\":true,\"action\":\"";
  appendJsonEscaped(body, action->id);
  body += "\"}";
  sendJson(200, body);
}

static void handleNotFound() {
  sendJson(404, "{\"error\":\"not found\"}");
}

void apiSetup() {
  static const char *collected[] = {"Authorization"};
  server.collectHeaders(collected, 1);
  if (String(API_TOKEN).startsWith("output-of")) {
    Serial.println("WARNING: API_TOKEN is still the example placeholder");
  }
  server.on("/health", HTTP_GET, handleHealth);
  server.on("/actions", HTTP_GET, handleActions);
  server.on(UriBraces("/action/{}"), HTTP_POST, handleAction);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.printf("HTTP API listening on port %u\n", API_PORT);
}

void apiLoop() {
  server.handleClient();
}
