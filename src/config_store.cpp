#include "config_store.h"

#include <Preferences.h>
#include "config.h"

static const char *NAMESPACE = "kvm";
static const size_t MAX_SSID = 32;
static const size_t MAX_PASSWORD = 63;

static String ssid;
static String password;

static String stored(Preferences &prefs, const char *key, const char *fallback) {
  String value = prefs.getString(key, "");
  return value.length() ? value : String(fallback);
}

void configLoad() {
  Preferences prefs;
  prefs.begin(NAMESPACE, true);
  ssid = stored(prefs, "ssid", WIFI_SSID);
  password = stored(prefs, "pass", WIFI_PASS);
  prefs.end();
}

const String &configWifiSsid() { return ssid; }
const String &configWifiPass() { return password; }
bool configHasWifi() { return ssid.length() > 0; }

static bool save(const char *key, const String &value) {
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) return false;
  bool ok = prefs.putString(key, value) == value.length();
  prefs.end();
  return ok;
}

bool configSetWifi(const String &newSsid, const String &newPassword) {
  if (!newSsid.length() || newSsid.length() > MAX_SSID || newPassword.length() > MAX_PASSWORD) return false;
  if (!save("ssid", newSsid) || !save("pass", newPassword)) return false;
  ssid = newSsid;
  password = newPassword;
  return true;
}

void configReset() {
  Preferences prefs;
  if (prefs.begin(NAMESPACE, false)) {
    prefs.clear();
    prefs.end();
  }
  configLoad();
}
