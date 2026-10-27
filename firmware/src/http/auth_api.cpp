#include "http/auth_api.h"

#include "core/action_log.h"
#include "auth/auth.h"
#include "core/json_util.h"
#include "auth/login_limiter.h"
#include "auth/session_store.h"
#include "auth/user_store.h"
#include "device/recovery_help.h"
#include "net/provisioning.h"

static WebServer *web = nullptr;

static void sendJson(int status, const String &body) {
  web->sendHeader("Cache-Control", "no-store");
  web->send(status, "application/json; charset=utf-8", body);
}

static void sendTooManyAttempts(uint32_t wait) {
  String message = "Too many attempts. Try again in " + String(wait) + " seconds.";
  String body = jsonError("too many attempts", message.c_str());
  body.remove(body.length() - 1);
  body += ",\"retryAfter\":" + String(wait) + "}";
  web->sendHeader("Retry-After", String(wait));
  sendJson(429, body);
}

static uint32_t clientIp() {
  return (uint32_t)web->client().remoteIP();
}

static void handleLogin() {
  const uint32_t startMs = millis();
  String client = web->client().remoteIP().toString();

  uint32_t wait = loginRetryAfter(clientIp());
  if (wait) {
    sendTooManyAttempts(wait);
    return;
  }

  String username = web->arg("username");
  username.trim();
  String password = web->arg("password");
  if (username.isEmpty() || username.length() > 64 || password.isEmpty() || password.length() > 256) {
    sendJson(400, jsonError("username and password are required"));
    return;
  }

  Role role;
  if (!userVerify(username, password, &role)) {
    loginFailed(clientIp());
    Serial.printf("API %s: failed sign-in\n", client.c_str());
    String tried = username;
    tried.toLowerCase();
    if (userNameValid(tried)) logAdd(client.c_str(), "login", 401, millis() - startMs, tried.c_str(), LogWho::Attempt);
    else logAdd(client.c_str(), "login", 401, millis() - startMs);
    sendJson(401, jsonError("invalid username or password"));
    return;
  }

  loginSucceeded(clientIp());
  username.toLowerCase();
  String token = sessionCreate(username, role);
  Serial.printf("API %s: %s signed in\n", client.c_str(), username.c_str());
  logAdd(client.c_str(), "login", 200, millis() - startMs, username.c_str(), LogWho::User);
  sendJson(200, "{\"token\":\"" + token + "\",\"user\":\"" + username + "\",\"role\":\"admin\",\"expiresIn\":" +
                    String((unsigned long)(SESSION_IDLE_MS / 1000)) + "}");
}

static void handleLogout() {
  Principal who;
  int denied = authoriseSession(*web, &who);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }
  sessionDestroy(who.token);
  web->sendHeader("Cache-Control", "no-store");
  web->send(204);
}

static void handlePassword() {
  const uint32_t startMs = millis();
  String client = web->client().remoteIP().toString();

  Principal who;
  int denied = authoriseSession(*web, &who);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }

  uint32_t wait = loginRetryAfter(clientIp());
  if (wait) {
    sendTooManyAttempts(wait);
    return;
  }

  String current = web->arg("current_password");
  String next = web->arg("new_password");
  if (current.isEmpty() || current.length() > 256 || next.isEmpty() || next.length() > 256) {
    sendJson(400, jsonError("current and new password are required"));
    return;
  }

  if (web->hasArg("confirm_password") && web->arg("confirm_password") != next) {
    sendJson(400, jsonError("the two new passwords do not match"));
    return;
  }

  if (!userVerify(who.user, current)) {
    loginFailed(clientIp());
    Serial.printf("API %s: %s gave the wrong current password\n", client.c_str(), who.user.c_str());
    logAdd(client.c_str(), "password", 400, millis() - startMs, who.user.c_str(), LogWho::User);
    sendJson(400, jsonError("the current password is incorrect"));
    return;
  }
  loginSucceeded(clientIp());

  const char *problem = nullptr;
  if (!passwordValid(next)) problem = "the new password must be 8 to 128 characters";
  else if (next == current) problem = "the new password must be different from the current one";
  else if (next.equalsIgnoreCase(who.user)) problem = "the new password must not be the same as the username";
  if (problem) {
    sendJson(400, jsonError(problem));
    return;
  }

  if (!userSetPassword(who.user, next)) {
    sendJson(500, jsonError("the password could not be saved"));
    return;
  }
  sessionDestroyUserExcept(who.user, who.token);
  Serial.printf("API %s: %s changed their password\n", client.c_str(), who.user.c_str());
  logAdd(client.c_str(), "password", 200, millis() - startMs, who.user.c_str(), LogWho::User);
  sendJson(200, "{\"ok\":true}");
}

static void handleSession() {
  Principal who = authenticate(*web);
  if (!who.authenticated) {
    sendJson(401, jsonError("unauthorised"));
    return;
  }

  String scopes;
  const KvmProfile *profile = who.profile();
  if (profile) appendScopeNamesJson(*profile, scopes, who.scopes);
  String body = "{\"type\":\"";
  body += who.viaKey ? "key" : "session";
  body += "\",\"user\":\"";
  appendJsonEscaped(body, who.user.c_str());
  body += "\",\"role\":\"";
  body += who.admin ? "admin" : "user";
  body += "\",\"admin\":";
  body += who.admin ? "true" : "false";
  if (who.viaKey) body += ",\"keyId\":\"" + who.keyId + "\"";
  body += ",\"scopes\":[" + scopes + "]}";
  sendJson(200, body);
}

static void handleRecovery() {
  sendJson(200, recoveryHelpJson(provisioningNetworkName()));
}

void authRegister(WebServer &server) {
  web = &server;
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/logout", HTTP_POST, handleLogout);
  server.on("/api/session", HTTP_GET, handleSession);
  server.on("/api/password", HTTP_POST, handlePassword);
  server.on("/api/recovery", HTTP_GET, handleRecovery);
}
