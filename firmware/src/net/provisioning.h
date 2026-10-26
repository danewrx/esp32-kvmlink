#pragma once

#include <WebServer.h>

void provisioningSetup();
void provisioningLoop();
void provisioningRegister(WebServer &server);

// Name of the setup network this board opens, for example KVM-Setup-C0E8.
String provisioningNetworkName();

bool provisioningActive();

// While setup is active, redirects unknown URLs (captive-portal probes) to the setup page.
bool provisioningHandleNotFound(WebServer &server);
