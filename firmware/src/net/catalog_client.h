#pragma once

#include <Arduino.h>

#ifndef KVM_CATALOG_BASE_URL
#define KVM_CATALOG_BASE_URL "https://raw.githubusercontent.com/danewrx/net-kvm-esp32/main/catalog/"
#endif

#ifndef KVM_CATALOG_ALLOW_HTTP
#define KVM_CATALOG_ALLOW_HTTP 0
#endif

bool catalogFetch(String &json, String &message);
bool catalogInstall(const String &id, String &message);
String catalogAssetUrl(const char *relative);
