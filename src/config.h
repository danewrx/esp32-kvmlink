#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif

// The setup network is open by default. Enable WPA2 with -DSETUP_AP_PASSWORD_ENABLED=1.
#ifndef SETUP_AP_PASSWORD_ENABLED
#define SETUP_AP_PASSWORD_ENABLED 0
#endif
// The setup network closes after this long if nobody is using it. Restart the board to open it again.
#ifndef SETUP_WINDOW_MS
#define SETUP_WINDOW_MS (15UL * 60UL * 1000UL)
#endif
#ifndef SETUP_AP_PASSWORD
#define SETUP_AP_PASSWORD "kvm-setup"
#endif
