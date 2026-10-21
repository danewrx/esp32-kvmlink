#include "auth.h"

#include "session_store.h"

static const char BEARER[] = "Bearer ";

Principal authenticate(WebServer &server, bool refresh) {
  Principal who;
  String header = server.header("Authorization");
  if (!header.startsWith(BEARER)) return who;

  String token = header.substring(sizeof(BEARER) - 1);
  String user;
  Role role;
  if (!sessionLookup(token, user, role, refresh)) return who;

  who.authenticated = true;
  who.admin = role == Role::Admin;
  who.scopes = SCOPE_ALL;
  who.user = user;
  who.token = token;
  return who;
}

int authorise(WebServer &server, uint32_t scope, Principal *out, bool refresh) {
  Principal who = authenticate(server, refresh);
  if (out) *out = who;
  if (!who.authenticated) return 401;
  return who.allows(scope) ? 0 : 403;
}
