#pragma once

#include <WebServer.h>
#include "scopes.h"

struct Principal {
  bool authenticated = false;
  bool admin = false;
  String user;
  uint32_t scopes = 0;
  String token;

  bool allows(uint32_t scope) const { return authenticated && (admin || (scopes & scope) == scope); }
};

// Reads "Authorization: Bearer <token>" and resolves it
Principal authenticate(WebServer &server, bool refresh = true);

// 0 if allowed, 401 if there is no valid credential, 403 if it lacks scope
int authorise(WebServer &server, uint32_t scope, Principal *who = nullptr, bool refresh = true);
