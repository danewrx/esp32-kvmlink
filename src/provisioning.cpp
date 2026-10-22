#include "provisioning.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_wifi_types.h>
#include "api_server.h"
#include "config.h"
#include "config_store.h"
#include "api_key_store.h"
#include "html_escape.h"
#include "html_template.h"
#include "user_store.h"
#include "wifi_manager.h"

static_assert(!SETUP_AP_PASSWORD_ENABLED || sizeof(SETUP_AP_PASSWORD) - 1 >= 8,
              "SETUP_AP_PASSWORD must be at least 8 characters (WPA2)");

#define EMBEDDED(name) \
  extern "C" const uint8_t _binary_web_##name##_start[]; \
  extern "C" const uint8_t _binary_web_##name##_end[]

EMBEDDED(setup_page_html);
EMBEDDED(setup_form_html);
EMBEDDED(setup_networks_html);
EMBEDDED(setup_option_html);
EMBEDDED(setup_status_html);

#define RENDER(name, ...) renderTemplate(_binary_web_##name##_start, _binary_web_##name##_end, __VA_ARGS__)

static const uint16_t DNS_PORT = 53;
static const uint32_t CONNECT_TIMEOUT_MS = 20000;
static const uint32_t SUCCESS_GRACE_MS = 5000;
static const uint32_t SUCCESS_MAX_WAIT_MS = 30000;
static const size_t MAX_NETWORKS = 20;

enum class State { Idle, Connecting, Connected, Failed };

static WebServer *portal = nullptr;
static DNSServer dns;
static bool active = false;
static bool accountOnly = false;
static uint32_t openedAt = 0;
static State state = State::Idle;
static String apIp;
static String pendingSsid;
static String pendingPassword;
static String pendingUser;
static String pendingAccountPassword;
static String connectedIp;
static String failReason;
static volatile bool attemptGotIp = false;
static volatile uint8_t attemptFailReason = 0;
static uint32_t connectDeadline = 0;
static uint32_t closeAt = 0;

static void onAttemptEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
    const uint8_t *b = info.wifi_sta_connected.bssid;
    Serial.printf("Setup: associated with %02X:%02X:%02X:%02X:%02X:%02X on channel %u (auth mode %d)\n", b[0], b[1],
                  b[2], b[3], b[4], b[5], info.wifi_sta_connected.channel, info.wifi_sta_connected.authmode);
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    attemptGotIp = true;
    Serial.printf("Setup: got IP %s\n", WiFi.localIP().toString().c_str());
  } else if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
    Serial.printf("Setup: phone joined the setup network (%u connected)\n", (unsigned)WiFi.softAPgetStationNum());
  } else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
    Serial.printf("Setup: phone left the setup network (%u connected)\n", (unsigned)WiFi.softAPgetStationNum());
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint8_t reason = info.wifi_sta_disconnected.reason;
    Serial.printf("Setup: disconnected, reason %u%s\n", reason, reason == WIFI_REASON_ASSOC_LEAVE ? " (ignored)" : "");
    if (reason != WIFI_REASON_ASSOC_LEAVE) attemptFailReason = reason;
  }
}

static const char *failureText(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
      return "that network was not found.";
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      return "the password was not accepted.";
    default:
      return "the network refused the connection.";
  }
}

static String apName() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char name[20];
  snprintf(name, sizeof(name), "KVM-Setup-%02X%02X", mac[4], mac[5]);
  return name;
}

static bool isHtmxRequest() {
  return portal->hasHeader("HX-Request");
}

// htmx requests get the bare fragment; a plain browser request (first visit, or a
// browser without JavaScript) gets the same fragment inside the full page.
static void sendPage(int status, const String &body, bool refresh = false) {
  portal->sendHeader("Cache-Control", "no-store");
  portal->sendHeader("X-Content-Type-Options", "nosniff");
  if (isHtmxRequest()) {
    portal->send(status, "text/html; charset=utf-8", body);
    return;
  }

  String html = RENDER(setup_page_html, {{"refresh", refresh ? "1" : ""}, {"content", body}});

  portal->sendHeader("Content-Security-Policy",
                     "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                     "base-uri 'none'; form-action 'self'; frame-ancestors 'none'");
  portal->send(status, "text/html; charset=utf-8", html);
}

static void redirect(const String &location) {
  portal->sendHeader("Location", location);
  portal->sendHeader("Cache-Control", "no-store");
  portal->send(303);
}

static void startScan() {
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
}

static size_t renderNetworkOptions(String &html) {
  int found = WiFi.scanComplete();
  int order[MAX_NETWORKS];
  size_t count = 0;

  for (int i = 0; i < found && count < MAX_NETWORKS; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    bool duplicate = false;
    for (size_t j = 0; j < count; j++) {
      if (WiFi.SSID(order[j]) == WiFi.SSID(i)) {
        if (WiFi.RSSI(i) > WiFi.RSSI(order[j])) order[j] = i;
        duplicate = true;
        break;
      }
    }
    if (!duplicate) order[count++] = i;
  }
  for (size_t a = 1; a < count; a++) {
    int key = order[a];
    size_t b = a;
    for (; b > 0 && WiFi.RSSI(order[b - 1]) < WiFi.RSSI(key); b--) order[b] = order[b - 1];
    order[b] = key;
  }

  for (size_t i = 0; i < count; i++) {
    html += RENDER(setup_option_html, {{"name", WiFi.SSID(order[i])},
                                       {"open", WiFi.encryptionType(order[i]) == WIFI_AUTH_OPEN ? "1" : ""},
                                       {"rssi", String(WiFi.RSSI(order[i]))}});
  }
  return count;
}

static size_t renderNetworks(String &html) {
  bool scanning = WiFi.scanComplete() == WIFI_SCAN_RUNNING;
  String options;
  size_t networks = renderNetworkOptions(options);
  html += RENDER(setup_networks_html, {{"scanning", scanning ? "1" : ""},
                                       {"empty", !scanning && !networks ? "1" : ""},
                                       {"options", options}});
  return networks;
}

static const char *accountError(const String &username, const String &password, const String &confirm) {
  if (!userNameValid(username)) return "The username must be 1 to 32 letters, numbers, dots, dashes or underscores.";
  if (!passwordValid(password)) return "The account password must be 8 to 128 characters.";
  if (password != confirm) return "The two account passwords do not match.";
  if (password.equalsIgnoreCase(username)) return "The account password must not be the same as the username.";
  return nullptr;
}

static void renderForm(int status, const String &error, const String &username) {
  String networks;
  if (!accountOnly) renderNetworks(networks);
  sendPage(status, RENDER(setup_form_html, {{"error", error},
                                            {"claim", accountOnly ? "1" : ""},
                                            {"networks", networks},
                                            {"username", username}}));
}

static void handleRoot() {
  if (!active) {
    portal->sendHeader("Location", "/");
    portal->send(303);
    return;
  }
  if (state == State::Connecting || state == State::Connected) {
    redirect("/setup/status");
    return;
  }

  String error;
  if (state == State::Failed) error = "Could not join " + pendingSsid + ": " + failReason + " Try again below.";
  renderForm(200, error, pendingUser.length() ? pendingUser : String("admin"));
}

static void handleRescan() {
  if (!active) {
    portal->sendHeader("Location", "/");
    portal->send(303);
    return;
  }
  startScan();
  if (!isHtmxRequest()) {
    redirect("/setup");
    return;
  }
  String html;
  renderNetworks(html);
  sendPage(200, html);
}

static void handleNetworks() {
  if (!active || !isHtmxRequest()) {
    redirect("/setup");
    return;
  }
  String html;
  renderNetworks(html);
  sendPage(200, html);
}

static void handleClaim() {
  String username = portal->arg("username");
  username.trim();
  String accountPassword = portal->arg("account_password");
  String accountConfirm = portal->arg("account_confirm");
  Serial.printf("Setup: account form submitted for \"%s\"\n", username.c_str());

  const char *error = accountError(username, accountPassword, accountConfirm);
  if (error) {
    renderForm(400, error, username);
    return;
  }

  userStoreReset();
  apiKeyStoreReset();
  if (!userCreate(username, accountPassword, Role::Admin)) {
    renderForm(500, "The admin account could not be saved.", username);
    return;
  }

  pendingUser = username;
  pendingUser.toLowerCase();
  connectedIp = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String();
  state = State::Connected;
  closeAt = millis() + SUCCESS_MAX_WAIT_MS;
  Serial.printf("Setup: admin account \"%s\" created\n", username.c_str());
  redirect("/setup/status");
}

static void handleSave() {
  if (!active) {
    portal->sendHeader("Location", "/");
    portal->send(303);
    return;
  }
  if (state == State::Connecting || state == State::Connected) {
    redirect("/setup/status");
    return;
  }
  if (accountOnly) {
    handleClaim();
    return;
  }

  String ssid = portal->arg("ssid_manual");
  bool typed = ssid.length() > 0;
  if (!typed) ssid = portal->arg("ssid");
  String password = portal->arg("password");
  String username = portal->arg("username");
  username.trim();
  String accountPassword = portal->arg("account_password");
  String accountConfirm = portal->arg("account_confirm");
  Serial.printf("Setup: form submitted, network \"%s\" (%s), Wi-Fi password length %u, account \"%s\"\n", ssid.c_str(),
                typed ? "typed" : "chosen from list", (unsigned)password.length(), username.c_str());
  for (int i = 0; i < WiFi.scanComplete(); i++) {
    if (WiFi.SSID(i) != ssid) continue;
    Serial.printf("Setup:   candidate %s channel %d signal %d dBm security %d\n", WiFi.BSSIDstr(i).c_str(),
                  (int)WiFi.channel(i), (int)WiFi.RSSI(i), (int)WiFi.encryptionType(i));
  }

  const char *error = nullptr;
  if (!ssid.length() || ssid.length() > 32) error = "Choose a network, or type its name (up to 32 characters).";
  else if (password.length() > 63) error = "The password is too long (up to 63 characters).";
  else if (password.length() && password.length() < 8) error = "A Wi-Fi password is at least 8 characters.";
  else error = accountError(username, accountPassword, accountConfirm);

  if (error) {
    renderForm(400, error, username);
    return;
  }

  pendingSsid = ssid;
  pendingPassword = password;
  pendingUser = username;
  pendingUser.toLowerCase();
  pendingAccountPassword = accountPassword;
  failReason = "";
  attemptGotIp = false;
  attemptFailReason = 0;
  state = State::Connecting;
  connectDeadline = millis() + CONNECT_TIMEOUT_MS;
  redirect("/setup/status");
  WiFi.disconnect();
  WiFi.begin(pendingSsid.c_str(), pendingPassword.c_str());
  Serial.printf("Setup: trying to join \"%s\"\n", pendingSsid.c_str());
}

static String addressText() {
  String address = connectedIp;
  if (HTTP_PORT != 80) address += ":" + String(HTTP_PORT);
  return address;
}

static void handleStatus() {
  if (!active) {
    portal->sendHeader("Location", "/");
    portal->send(303);
    return;
  }
  if (state == State::Idle) {
    redirect("/setup");
    return;
  }

  bool connecting = state == State::Connecting;
  bool joined = state == State::Connected && !accountOnly;
  bool claimed = state == State::Connected && accountOnly;
  bool failed = state == State::Failed;
  String html = RENDER(setup_status_html, {{"connecting", connecting ? "1" : ""},
                                           {"joined", joined ? "1" : ""},
                                           {"claimed", claimed ? "1" : ""},
                                           {"failed", failed ? "1" : ""},
                                           {"ssid", pendingSsid},
                                           {"user", pendingUser},
                                           {"address", connectedIp.length() ? addressText() : String()},
                                           {"reason", failReason}});
  sendPage(200, html, connecting);
  if (state == State::Connected && (int32_t)(closeAt - (millis() + SUCCESS_GRACE_MS)) > 0) {
    closeAt = millis() + SUCCESS_GRACE_MS;
  }
}

static void handleRetry() {
  if (!active) {
    portal->sendHeader("Location", "/");
    portal->send(303);
    return;
  }
  if (state == State::Failed) state = State::Idle;
  redirect("/setup");
}

bool provisioningHandleNotFound(WebServer &server) {
  if (!active) return false;
  server.sendHeader("Location", "http://" + apIp + "/setup");
  server.sendHeader("Cache-Control", "no-store");
  server.send(303);
  return true;
}

bool provisioningActive() {
  return active;
}

void provisioningRegister(WebServer &server) {
  portal = &server;
  server.on("/setup", HTTP_GET, handleRoot);
  server.on("/setup/rescan", HTTP_GET, handleRescan);
  server.on("/setup/networks", HTTP_GET, handleNetworks);
  server.on("/setup/save", HTTP_POST, handleSave);
  server.on("/setup/status", HTTP_GET, handleStatus);
  server.on("/setup/retry", HTTP_GET, handleRetry);

  static const char *probes[] = {"/generate_204", "/gen_204", "/hotspot-detect.html", "/library/test/success.html",
                                 "/connecttest.txt", "/ncsi.txt", "/redirect", "/canonical.html", "/success.txt",
                                 "/check_network_status.txt"};
  for (const char *path : probes) {
    server.on(path, HTTP_ANY, [&server]() { provisioningHandleNotFound(server); });
  }
}

void provisioningSetup() {
  accountOnly = configHasWifi();
  if (accountOnly && userCount() > 0) return;

  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);
  WiFi.onEvent(onAttemptEvent);
  String name = apName();
  bool secured = SETUP_AP_PASSWORD_ENABLED;
  WiFi.softAP(name.c_str(), secured ? SETUP_AP_PASSWORD : nullptr);
  apIp = WiFi.softAPIP().toString();

  dns.start(DNS_PORT, "*", WiFi.softAPIP());
  if (!accountOnly) startScan();
  openedAt = millis();

  active = true;
  Serial.printf("Setup network \"%s\" (%s) at %s\n", name.c_str(), secured ? "password protected" : "open", apIp.c_str());
}

static void closeSetupNetwork() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  active = false;
  Serial.println("Setup network closed");
  if (configHasWifi()) wifiStartStation();
}

void provisioningLoop() {
  if (!active) return;

  dns.processNextRequest();

  bool idle = state == State::Idle || state == State::Failed;
  if (idle && WiFi.softAPgetStationNum() == 0 && (uint32_t)(millis() - openedAt) >= SETUP_WINDOW_MS) {
    Serial.println("Setup window ended; restart the board to open it again");
    closeSetupNetwork();
    return;
  }

  if (state == State::Connecting) {
    if (attemptGotIp) {
      connectedIp = WiFi.localIP().toString();
      userStoreReset();
      apiKeyStoreReset();
      bool accountSaved = userCreate(pendingUser, pendingAccountPassword, Role::Admin);
      pendingAccountPassword = "";
      if (!accountSaved) {
        failReason = "the admin account could not be saved.";
      } else if (!configSetWifi(pendingSsid, pendingPassword)) {
        userStoreReset();
        failReason = "the settings could not be saved.";
      }

      if (failReason.length()) {
        state = State::Failed;
        WiFi.disconnect();
      } else {
        state = State::Connected;
        closeAt = millis() + SUCCESS_MAX_WAIT_MS;
        Serial.printf("Setup: joined \"%s\" at %s, admin account \"%s\" created\n", pendingSsid.c_str(),
                      connectedIp.c_str(), pendingUser.c_str());
      }
    } else if (attemptFailReason || (int32_t)(millis() - connectDeadline) >= 0) {
      failReason = attemptFailReason ? failureText(attemptFailReason) : "no response in time.";
      Serial.printf("Setup: failed to join \"%s\" (%s reason %u)\n", pendingSsid.c_str(), failReason.c_str(),
                    (unsigned)attemptFailReason);
      pendingAccountPassword = "";
      state = State::Failed;
      WiFi.disconnect();
    }
  }

  if (state == State::Connected && (int32_t)(millis() - closeAt) >= 0) closeSetupNetwork();
}
