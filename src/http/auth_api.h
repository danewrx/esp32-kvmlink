#pragma once

#include <WebServer.h>

// POST /api/login, POST /api/logout, GET /api/session, POST /api/password, GET /api/recovery (public)
void authRegister(WebServer &server);
