#pragma once

#include <WebServer.h>

void provisioningSetup();
void provisioningLoop();
void provisioningRegister(WebServer &server);

// Name of the setup network this board opens, using the project manifest prefix and a device-specific suffix.
String provisioningNetworkName();

bool provisioningActive();

// While setup is active, redirects unknown URLs (captive-portal probes) to the setup page.
bool provisioningHandleNotFound(WebServer &server);
