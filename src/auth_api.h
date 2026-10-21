#pragma once

#include <WebServer.h>

// POST /api/login, POST /api/logout, GET /api/session
void authRegister(WebServer &server);
