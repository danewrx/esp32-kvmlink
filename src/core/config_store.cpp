#include "core/config_store.h"

#include <Preferences.h>
#include "core/config.h"

static const char *NAMESPACE = "kvm";
static const size_t MAX_SSID = 32;
static const size_t MAX_PASSWORD = 63;

static String ssid;
static String password;

void configLoad() {
  Preferences prefs;
  prefs.begin(NAMESPACE, true);
  ssid = prefs.getString("ssid", "");
  password = prefs.getString("pass", "");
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
