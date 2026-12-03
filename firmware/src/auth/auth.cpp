#include "auth/auth.h"

#include <WebServer.h>
#include "auth/api_key_store.h"
#include "auth/session_store.h"

static const char BEARER[] = "Bearer ";

Principal authenticate(WebServer &server, bool refresh) {
  Principal who;
  String header = server.header("Authorization");
  if (!header.startsWith(BEARER)) return who;

  String token = header.substring(sizeof(BEARER) - 1);

  if (token.startsWith("kvm_")) {
    ApiKeyInfo key;
    if (!apiKeyVerify(token, key)) return who;
    who.authenticated = true;
    who.scopes = key.scopes;
    who.user = key.name;
    who.viaKey = true;
    who.keyId = key.id;
    who.kvm = key.kvm;
    return who;
  }

  String user;
  Role role;
  if (!sessionLookup(token, user, role, refresh)) return who;
  if (role != Role::Admin && (role != Role::Operator || !multiAccountEnabled())) return who;

  who.authenticated = true;
  who.admin = role == Role::Admin;
  who.scopes = who.admin ? scopeAll() : scopeActionsAll();
  who.user = user;
  who.token = token;
  return who;
}

int authorise(WebServer &server, uint64_t scope, Principal *out, bool refresh) {
  Principal who = authenticate(server, refresh);
  if (out) *out = who;
  if (!who.authenticated) return 401;
  return who.allows(scope) ? 0 : 403;
}

int authoriseSession(WebServer &server, Principal *out) {
  Principal who = authenticate(server);
  if (out) *out = who;
  if (!who.authenticated) return 401;
  return who.viaKey ? 403 : 0;
}

int authoriseAdmin(WebServer &server, Principal *out) {
  Principal who;
  int denied = authoriseSession(server, &who);
  if (out) *out = who;
  if (denied) return denied;
  return who.admin ? 0 : 403;
}
