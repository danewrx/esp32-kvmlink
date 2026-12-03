#pragma once

#include <Arduino.h>

const char *setupWifiError(const String &ssid, const String &password);
const char *setupAccountError(const String &username, const String &password, const String &confirm);
