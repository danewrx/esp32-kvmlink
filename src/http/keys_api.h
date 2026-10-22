#pragma once

#include <WebServer.h>

// GET/POST /api/keys, DELETE /api/keys/<id>, GET /api/scopes - all require a signed-in session.
void keysRegister(WebServer &server);
