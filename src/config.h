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
#ifndef API_TOKEN
#define API_TOKEN ""
#endif

// Setup network password: off by default (open). Enable with -DSETUP_AP_PASSWORD_ENABLED=1.
#ifndef SETUP_AP_PASSWORD_ENABLED
#define SETUP_AP_PASSWORD_ENABLED 0
#endif
#ifndef SETUP_AP_PASSWORD
#define SETUP_AP_PASSWORD "kvm-setup"
#endif
