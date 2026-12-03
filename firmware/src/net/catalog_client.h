#pragma once

#include <Arduino.h>

#ifndef KVM_CATALOG_BASE_URL
#define KVM_CATALOG_BASE_URL "https://raw.githubusercontent.com/danewrx/esp32-kvmlink/main/catalog/"
#endif

String catalogBaseUrl();
bool catalogFetch(String &json, String &message);
bool catalogInstall(const String &id, String &message);
String catalogAssetUrl(const char *relative);
