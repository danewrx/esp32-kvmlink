#include "config_store.h"

#include <Preferences.h>
#include "config.h"

static const char *NAMESPACE = "kvm";
static const size_t MAX_SSID = 32;
static const size_t MAX_PASSWORD = 63;
static const size_t MAX_TOKEN = 64;

static String ssid;
static String password;
static String token;

static String stored(Preferences &prefs, const char *key, const char *fallback) {
  String value = prefs.getString(key, "");
  return value.length() ? value : String(fallback);
}

void configLoad() {
  Preferences prefs;
  prefs.begin(NAMESPACE, true);
  ssid = stored(prefs, "ssid", WIFI_SSID);
  password = stored(prefs, "pass", WIFI_PASS);
  token = stored(prefs, "token", API_TOKEN);
  prefs.end();
}

const String &configWifiSsid() { return ssid; }
const String &configWifiPass() { return password; }
const String &configApiToken() { return token; }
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

bool configSetApiToken(const String &newToken) {
  if (!newToken.length() || newToken.length() > MAX_TOKEN) return false;
  if (!save("token", newToken)) return false;
  token = newToken;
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
