#include "auth_api.h"

#include "action_log.h"
#include "auth.h"
#include "login_limiter.h"
#include "session_store.h"
#include "user_store.h"

static WebServer *web = nullptr;

static void sendJson(int status, const String &body) {
  web->sendHeader("Cache-Control", "no-store");
  web->send(status, "application/json; charset=utf-8", body);
}

static uint32_t clientIp() {
  return (uint32_t)web->client().remoteIP();
}

static void handleLogin() {
  const uint32_t startMs = millis();
  String client = web->client().remoteIP().toString();

  uint32_t wait = loginRetryAfter(clientIp());
  if (wait) {
    web->sendHeader("Retry-After", String(wait));
    sendJson(429, "{\"error\":\"too many attempts\",\"retryAfter\":" + String(wait) + "}");
    return;
  }

  String username = web->arg("username");
  String password = web->arg("password");
  if (username.isEmpty() || username.length() > 64 || password.isEmpty() || password.length() > 256) {
    sendJson(400, "{\"error\":\"username and password are required\"}");
    return;
  }

  Role role;
  if (!userVerify(username, password, &role)) {
    loginFailed(clientIp());
    Serial.printf("API %s: failed sign-in\\n", client.c_str());
    logAdd(client.c_str(), "login", 401, millis() - startMs);
    sendJson(401, "{\"error\":\"invalid username or password\"}");
    return;
  }

  loginSucceeded(clientIp());
  username.toLowerCase();
  String token = sessionCreate(username, role);
  Serial.printf("API %s: %s signed in\\n", client.c_str(), username.c_str());
  logAdd(client.c_str(), "login", 200, millis() - startMs);
  sendJson(200, "{\"token\":\"" + token + "\",\"user\":\"" + username + "\",\"role\":\"admin\",\"expiresIn\":" +
                    String((unsigned long)(SESSION_IDLE_MS / 1000)) + "}");
}

static void handleLogout() {
  Principal who = authenticate(*web);
  if (!who.authenticated) {
    sendJson(401, "{\"error\":\"unauthorised\"}");
    return;
  }
  sessionDestroy(who.token);
  web->sendHeader("Cache-Control", "no-store");
  web->send(204);
}

static void handleSession() {
  Principal who = authenticate(*web);
  if (!who.authenticated) {
    sendJson(401, "{\"error\":\"unauthorised\"}");
    return;
  }

  String scopes;
  for (uint32_t bit = 1; bit <= SCOPE_LOG_READ; bit <<= 1) {
    if (!who.allows(bit)) continue;
    if (scopes.length()) scopes += ',';
    scopes += "\"" + String(scopeName(bit)) + "\"";
  }
  sendJson(200, "{\"user\":\"" + who.user + "\",\"role\":\"" + (who.admin ? "admin" : "user") +
                    "\",\"admin\":" + (who.admin ? "true" : "false") + ",\"scopes\":[" + scopes + "]}");
}

void authRegister(WebServer &server) {
  web = &server;
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/logout", HTTP_POST, handleLogout);
  server.on("/api/session", HTTP_GET, handleSession);
}
