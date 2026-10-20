#pragma once


#if !__has_include("secrets.h")
#error "include/secrets.h is missing. Run: cp include/secrets.example.h include/secrets.h (then fill it in)"
#else

#include "secrets.h"

#ifndef WIFI_SSID
#error "include/secrets.h does not define WIFI_SSID"
#endif
#ifndef WIFI_PASS
#error "include/secrets.h does not define WIFI_PASS"
#endif
#ifndef API_TOKEN
#error "include/secrets.h does not define API_TOKEN"
#endif

#endif
