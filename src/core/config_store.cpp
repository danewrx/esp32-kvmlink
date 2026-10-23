#include "core/config_store.h"

#include <Preferences.h>
#include "core/config.h"
#include "kvm/profile.h"

static const char *NAMESPACE = "kvm";
static const size_t MAX_SSID = 32;
static const size_t MAX_PASSWORD = 63;

static String ssid;
static String password;
static String kvmId;

void configLoad() {
  Preferences prefs;
  prefs.begin(NAMESPACE, true);
  ssid = prefs.getString("ssid", "");
  password = prefs.getString("pass", "");
  kvmId = prefs.getString("kvm_profile", "");
  prefs.end();
}

const String &configWifiSsid() { return ssid; }
const String &configWifiPass() { return password; }
bool configHasWifi() { return ssid.length() > 0; }
const String &configKvmProfile() { return kvmId; }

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

bool configSetKvmProfile(const String &id) {
  if (!id.length() || id.length() > KVM_ID_MAX || !save("kvm_profile", id)) return false;
  kvmId = id;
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
