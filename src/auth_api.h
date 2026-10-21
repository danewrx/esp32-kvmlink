#pragma once

#include <WebServer.h>

// POST /api/login, POST /api/logout, GET /api/session, POST /api/password
void authRegister(WebServer &server);
