#pragma once

#include <WebServer.h>

constexpr char SETUP_CODE_HEADER[] = "X-KVMLink-Setup-Code";

void provisioningSetup();
void provisioningLoop();
void provisioningRegister(WebServer &server);

// Name of the setup network this board opens, using the project manifest prefix and a device-specific suffix.
String provisioningNetworkName();

// Whether the active portal is being reached at the setup network's IP.
bool provisioningOnSetupNetwork(WebServer &server);

// While setup is active, redirects unknown URLs (captive-portal probes) to the setup page.
bool provisioningHandleNotFound(WebServer &server);
