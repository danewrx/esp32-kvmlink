#pragma once

#include <WebServer.h>

// Installed profiles and selection, catalogue browsing, install/import and removal. Mutations require an admin session.
void kvmApiRegister(WebServer &server);
