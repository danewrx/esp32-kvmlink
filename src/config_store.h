#pragma once

#include <Arduino.h>
void configLoad();

const String &configWifiSsid();
const String &configWifiPass();
bool configHasWifi();

bool configSetWifi(const String &ssid, const String &password);

// Removes every stored value, so the compile-time defaults apply again.
void configReset();
