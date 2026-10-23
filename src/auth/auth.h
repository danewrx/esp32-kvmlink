#pragma once

#include <WebServer.h>
#include "auth/scopes.h"

struct Principal {
  bool authenticated = false;
  bool admin = false;
  String user;
  uint64_t scopes = 0;
  String token;
  bool viaKey = false;
  String keyId;

  bool allows(uint64_t scope) const { return authenticated && (admin || (scopes & scope) == scope); }
};

// Reads "Authorization: Bearer <token>" and resolves it
Principal authenticate(WebServer &server, bool refresh = true);

// 0 if allowed, 401 if there is no valid credential, 403 if it lacks scope
int authorise(WebServer &server, uint64_t scope, Principal *who = nullptr, bool refresh = true);

// For account and key management, which an API key can never do: 0 for a signed-in session,
// 401 for no valid credential, 403 for an API key.
int authoriseSession(WebServer &server, Principal *who = nullptr);
