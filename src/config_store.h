#pragma once

#include <Arduino.h>

// Settings live in flash (NVS). A stored value wins; if none is stored, the compile-time
// default from secrets.h is used (empty when there is no secrets.h).
void configLoad();

const String &configWifiSsid();
const String &configWifiPass();
const String &configApiToken();
bool configHasWifi();

bool configSetWifi(const String &ssid, const String &password);
bool configSetApiToken(const String &token);

// Removes every stored value, so the compile-time defaults apply again.
void configReset();
