#pragma once

#include <Arduino.h>
void configLoad();

const String &configWifiSsid();
const String &configWifiPass();
bool configHasWifi();

bool configSetWifi(const String &ssid, const String &password);

// Id of the KVM profile in use, or empty for the default.
const String &configKvmProfile();
bool configSetKvmProfile(const String &id);

const String &configCatalogUrl();
bool configSetCatalogUrl(const String &url);
bool configClearCatalogUrl();

// Removes every stored value, so the compile-time defaults apply again.
void configReset();
