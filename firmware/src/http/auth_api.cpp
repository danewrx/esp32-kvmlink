#include "http/auth_api.h"

#include "core/action_log.h"
#include "auth/auth.h"
#include "core/json_util.h"
#include "auth/login_limiter.h"
#include "auth/session_store.h"
#include "auth/user_store.h"
#include "device/recovery_help.h"
#include "net/provisioning.h"
#include <uri/UriBraces.h>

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

static const char *roleName(Role role) { return role == Role::Admin ? "admin" : "operator"; }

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
  const bool multiple = multiAccountEnabled();
  const String defaultAdmin = multiple ? String() : defaultAdminName();
  if (!multiple && username.isEmpty()) username = defaultAdmin;
  String password = web->arg("password");
  if (username.isEmpty() || username.length() > 64 || password.isEmpty() || password.length() > 256) {
    sendJson(400, jsonError(multiple ? "username and password are required" : "password is required"));
    return;
  }

  Role role;
  if (!userVerify(username, password, &role) || (!multiple && !username.equalsIgnoreCase(defaultAdmin))) {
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
  sendJson(200, "{\"token\":\"" + token + "\",\"user\":\"" + username + "\",\"role\":\"" + roleName(role) + "\",\"expiresIn\":" +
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
  body += who.viaKey ? "user" : roleName(who.admin ? Role::Admin : Role::Operator);
  body += "\",\"admin\":";
  body += who.admin ? "true" : "false";
  if (who.viaKey) body += ",\"keyId\":\"" + who.keyId + "\"";
  else body += multiAccountEnabled() ? ",\"multipleAccounts\":true" : ",\"multipleAccounts\":false";
  body += ",\"scopes\":[" + scopes + "]}";
  sendJson(200, body);
}

static void handleRecovery() {
  sendJson(200, recoveryHelpJson(provisioningNetworkName()));
}

static bool requireAdmin(Principal &who) {
  int denied = authoriseAdmin(*web, &who);
  if (!denied) return true;
  sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
  return false;
}

static void handleAccountMode() {
  sendJson(200, multiAccountEnabled() ? "{\"multipleAccounts\":true}" : "{\"multipleAccounts\":false}");
}

static void handleSetAccountMode() {
  Principal who;
  if (!requireAdmin(who)) return;
  String enabled = web->arg("enabled");
  if (enabled != "true" && enabled != "false") {
    sendJson(400, jsonError("invalid setting", "Set enabled to true or false."));
    return;
  }
  const bool multiple = enabled == "true";
  if (multiple != multiAccountEnabled()) {
    if (!setMultiAccountEnabled(multiple)) {
      sendJson(500, jsonError("the account setting could not be saved"));
      return;
    }
    if (!multiple) {
      String name;
      Role role;
      for (size_t i = 0; userNameAt(i, name, &role); i++) {
        if (role == Role::Operator) sessionDestroyUser(name);
      }
    }
    logAdd(web->client().remoteIP().toString().c_str(), multiple ? "users:enable" : "users:disable", 200, 0, who.user.c_str(), LogWho::User);
  }
  handleAccountMode();
}

static bool requireUsers(Principal &who) {
  if (!requireAdmin(who)) return false;
  if (multiAccountEnabled()) return true;
  sendJson(409, jsonError("multiple accounts are disabled", "Enable multiple accounts in Settings first."));
  return false;
}

static void sendUsers() {
  String body = "{\"max\":" + String((unsigned)MAX_USERS) + ",\"users\":[";
  String name;
  Role role;
  for (size_t i = 0; userNameAt(i, name, &role); i++) {
    if (i) body += ',';
    body += "{\"username\":\"";
    appendJsonEscaped(body, name.c_str());
    body += "\",\"role\":\"" + String(roleName(role)) + "\"}";
  }
  sendJson(200, body + "]}");
}

static void handleUsers() {
  Principal who;
  if (requireUsers(who)) sendUsers();
}

static bool validateUserFields(String &name, const String &password, bool passwordRequired) {
  name.trim();
  name.toLowerCase();
  if (!userNameValid(name)) {
    sendJson(400, jsonError("invalid username", "Use 1 to 32 letters, numbers, dots, dashes or underscores."));
    return false;
  }
  if ((passwordRequired || !password.isEmpty()) && (!passwordValid(password) || password.equalsIgnoreCase(name))) {
    sendJson(400, jsonError("invalid password", "Use 8 to 128 UTF-8 bytes and a password different from the username."));
    return false;
  }
  return true;
}

static void handleCreateUser() {
  Principal who;
  if (!requireUsers(who)) return;
  String name = web->arg("username");
  String password = web->arg("password");
  if (!validateUserFields(name, password, true)) return;
  Role role;
  const bool taken = userRole(name, role);
  if (taken || userCount() >= MAX_USERS) {
    sendJson(409, jsonError("cannot add user", taken ? "That username is already in use." : "The account limit has been reached."));
    return;
  }
  if (!userCreate(name, password, Role::Operator)) {
    sendJson(500, jsonError("the account could not be saved"));
    return;
  }
  logAdd(web->client().remoteIP().toString().c_str(), "user:create", 201, 0, who.user.c_str(), LogWho::User);
  sendJson(201, "{\"ok\":true}");
}

static void handleChangeUser() {
  Principal who;
  if (!requireUsers(who)) return;
  String original = web->pathArg(0);
  original.toLowerCase();
  Role role;
  if (!userRole(original, role)) {
    sendJson(404, jsonError("no such user"));
    return;
  }
  if (role != Role::Operator) {
    sendJson(403, jsonError("the administrator account is protected"));
    return;
  }

  const bool removing = web->method() == HTTP_DELETE;
  bool saved;
  if (removing) {
    saved = userDelete(original);
  } else {
    String name = web->hasArg("username") ? web->arg("username") : original;
    String password = web->arg("password");
    if (!validateUserFields(name, password, false)) return;
    if (name != original && userRole(name, role)) {
      sendJson(409, jsonError("that username is already in use"));
      return;
    }
    if (name == original && password.isEmpty()) {
      sendJson(200, "{\"ok\":true}");
      return;
    }
    saved = userUpdate(original, name, password);
  }
  if (!saved) {
    sendJson(500, jsonError("the account change could not be saved"));
    return;
  }
  sessionDestroyUser(original);
  logAdd(web->client().remoteIP().toString().c_str(), removing ? "user:delete" : "user:update", 200, 0, who.user.c_str(), LogWho::User);
  sendJson(200, "{\"ok\":true}");
}

void authRegister(WebServer &server) {
  web = &server;
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/logout", HTTP_POST, handleLogout);
  server.on("/api/session", HTTP_GET, handleSession);
  server.on("/api/password", HTTP_POST, handlePassword);
  server.on("/api/recovery", HTTP_GET, handleRecovery);
  server.on("/api/account-mode", HTTP_GET, handleAccountMode);
  server.on("/api/account-mode", HTTP_PUT, handleSetAccountMode);
  server.on("/api/users", HTTP_GET, handleUsers);
  server.on("/api/users", HTTP_POST, handleCreateUser);
  server.on(UriBraces("/api/users/{}"), HTTP_PUT, handleChangeUser);
  server.on(UriBraces("/api/users/{}"), HTTP_DELETE, handleChangeUser);
}
