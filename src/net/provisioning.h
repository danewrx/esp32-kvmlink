#pragma once

#include <WebServer.h>

void provisioningSetup();
void provisioningLoop();
void provisioningRegister(WebServer &server);

bool provisioningActive();

// While setup is active, redirects unknown URLs (captive-portal probes) to the setup page.
bool provisioningHandleNotFound(WebServer &server);
