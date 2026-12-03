#include "project_config.h"
#include "net/provisioning.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_wifi_types.h>
#include "core/config.h"
#include "core/config_store.h"
#include "core/crypto_util.h"
#include "auth/api_key_store.h"
#include "core/json_util.h"
#include "auth/user_store.h"
#include "net/wifi_manager.h"
#include "net/setup_validation.h"

extern "C" const uint8_t _binary_web_setup_html_start[];
extern "C" const uint8_t _binary_web_setup_html_end[];

static const char *DEFAULT_ADMIN_NAME = "admin";
static const uint16_t DNS_PORT = 53;
static const uint32_t CONNECT_TIMEOUT_MS = 20000;
static const uint32_t SUCCESS_GRACE_MS = 5000;
static const uint32_t SUCCESS_MAX_WAIT_MS = 30000;
static const size_t MAX_NETWORKS = 20;
static const size_t SETUP_KEY_BYTES = 12;

enum class State { Idle, Connecting, WifiReady, Connected, Failed };
static bool networkOnlyAttempt = false;

static WebServer *portal = nullptr;
static DNSServer dns;
static bool active = false;
static bool accountOnly = false;
static uint32_t openedAt = 0;
static State state = State::Idle;
static IPAddress apIp;
static uint8_t setupKey[SETUP_KEY_BYTES];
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
  char name[33];
  snprintf(name, sizeof(name), "%s-%02X%02X", SETUP_NETWORK_NAME, mac[4], mac[5]);
  return name;
}

static void redirect(const String &location) {
  portal->sendHeader("Location", location);
  portal->sendHeader("Cache-Control", "no-store");
  portal->send(303);
}

static void sendJson(int status, const String &body) {
  portal->sendHeader("Cache-Control", "no-store");
  portal->sendHeader("X-Content-Type-Options", "nosniff");
  portal->send(status, "application/json; charset=utf-8", body);
}

static void sendError(int status, const char *message, const char *step = nullptr) {
  String body = jsonError(message);
  if (step) {
    body.remove(body.length() - 1);
    body += ",\"step\":\"";
    appendJsonEscaped(body, step);
    body += "\"}";
  }
  sendJson(status, body);
}

static bool requireSetupNetwork() {
  if (!active) {
    sendError(404, "Setup is closed. Restart the KVM to open it again.");
    return false;
  }
  if (!provisioningOnSetupNetwork(*portal)) {
    sendError(403, "Join the KVM setup Wi-Fi network to continue.");
    return false;
  }
  return true;
}

static void startScan() {
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
}

static void appendNetworksJson(String &out) {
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
    if (i) out += ',';
    out += "{\"ssid\":\"";
    appendJsonEscaped(out, WiFi.SSID(order[i]).c_str());
    out += "\",\"rssi\":" + String(WiFi.RSSI(order[i]));
    out += WiFi.encryptionType(order[i]) == WIFI_AUTH_OPEN ? ",\"open\":true}" : ",\"open\":false}";
  }
}

static String requestedSsid() {
  String manual = portal->arg("ssid_manual");
  return manual.length() ? manual : portal->arg("ssid");
}

static String addressText() {
  String address = connectedIp;
  if (HTTP_PORT != 80) address += ":" + String(HTTP_PORT);
  return address;
}

static const char *stateName() {
  switch (state) {
    case State::Connecting: return "connecting";
    case State::WifiReady:  return "wifi_connected";
    case State::Connected:  return "connected";
    case State::Failed:     return "failed";
    default:                return "idle";
  }
}

static void handlePage() {
  if (!active) {
    redirect("/");
    return;
  }
  if (!requireSetupNetwork()) return;
  portal->sendHeader("Cache-Control", "no-store");
  portal->sendHeader("X-Content-Type-Options", "nosniff");
  portal->sendHeader("Content-Security-Policy",
                     "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                     "base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  portal->send_P(200, "text/html; charset=utf-8", (PGM_P)_binary_web_setup_html_start,
                 _binary_web_setup_html_end - _binary_web_setup_html_start);
}

static void handleState() {
  if (!requireSetupNetwork()) return;

  String body = String("{\"mode\":\"") + (accountOnly ? "claim" : "full") + "\",\"state\":\"" + stateName() + "\"";
  body += ",\"scanning\":";
  body += !accountOnly && WiFi.scanComplete() == WIFI_SCAN_RUNNING ? "true" : "false";
  body += ",\"wifiConnected\":";
  body += (state == State::WifiReady || state == State::Connected) && WiFi.status() == WL_CONNECTED ? "true" : "false";
  body += ",\"networks\":[";
  if (!accountOnly) appendNetworksJson(body);
  body += "],\"ssid\":\"";
  appendJsonEscaped(body, pendingSsid.c_str());
  body += "\",\"user\":\"";
  appendJsonEscaped(body, pendingUser.c_str());
  body += "\",\"username\":\"";
  appendJsonEscaped(body, pendingUser.length() ? pendingUser.c_str() : DEFAULT_ADMIN_NAME);
  body += "\",\"url\":\"";
  if (connectedIp.length()) appendJsonEscaped(body, ("http://" + addressText() + "/").c_str());
  body += "\",\"reason\":\"";
  appendJsonEscaped(body, failReason.c_str());
  body += "\",\"wifiHelp\":\"Choose the Wi-Fi network your KVM should join. Only 2.4 GHz networks are supported.\"";
  body += ",\"wifiPasswordHelp\":\"Leave the password empty if this network does not require one.\"}";
  sendJson(200, body);

  if (state == State::Connected && (int32_t)(closeAt - (millis() + SUCCESS_GRACE_MS)) > 0) {
    closeAt = millis() + SUCCESS_GRACE_MS;
  }
}

static void handleScan() {
  if (!requireSetupNetwork()) return;
  if (state == State::Connecting || state == State::Connected) {
    sendError(409, "Setup is already in progress.");
    return;
  }
  if (!accountOnly) startScan();
  sendJson(202, "{}");
}

static void handleConnect() {
  if (!requireSetupNetwork()) return;
  if (accountOnly || state == State::Connecting || state == State::Connected) {
    sendError(409, "A network connection cannot be started right now.", "wifi");
    return;
  }
  String ssid = requestedSsid();
  String password = portal->arg("password");
  const char *error = setupWifiError(ssid, password);
  if (error) {
    sendError(400, error, "wifi");
    return;
  }
  pendingSsid = ssid;
  pendingPassword = password;
  pendingAccountPassword = "";
  networkOnlyAttempt = true;
  connectedIp = "";
  failReason = "";
  attemptGotIp = false;
  attemptFailReason = 0;
  state = State::Connecting;
  connectDeadline = millis() + CONNECT_TIMEOUT_MS;
  sendJson(202, "{}");
  WiFi.disconnect();
  WiFi.begin(pendingSsid.c_str(), pendingPassword.c_str());
}

static bool finishSetup() {
  userStoreReset();
  apiKeyStoreReset();
  bool accountSaved = userCreate(pendingUser, pendingAccountPassword, Role::Admin);
  pendingAccountPassword = "";
  if (!accountSaved) failReason = "the admin account could not be saved.";
  else if (!configSetWifi(pendingSsid, pendingPassword)) {
    userStoreReset();
    failReason = "the settings could not be saved.";
  }
  if (failReason.length()) {
    state = State::Failed;
    WiFi.disconnect();
    return false;
  }
  pendingPassword = "";
  state = State::Connected;
  closeAt = millis() + SUCCESS_MAX_WAIT_MS;
  return true;
}

static String requestedUsername() {
  String username = portal->arg("username");
  username.trim();
  return username.isEmpty() ? String(DEFAULT_USERNAME) : username;
}

static void handleValidate() {
  if (!requireSetupNetwork()) return;
  if (state == State::Connecting || state == State::Connected) {
    sendError(409, "Setup is already in progress.");
    return;
  }
  String step = portal->arg("step");
  String value;
  const char *error = nullptr;
  const char *field = nullptr;
  if (step == "wifi" && !accountOnly) {
    value = requestedSsid();
    error = setupWifiError(value, portal->arg("password"));
    field = "ssid";
  } else if (step == "account") {
    value = requestedUsername();
    error = setupAccountError(value, portal->arg("account_password"), portal->arg("account_confirm"));
    value.toLowerCase();
    field = "username";
  } else {
    sendError(400, "Unknown setup step.");
    return;
  }
  if (error) {
    sendError(400, error, step.c_str());
    return;
  }
  String body = "{\"ok\":true,\"" + String(field) + "\":\"";
  appendJsonEscaped(body, value.c_str());
  body += "\"}";
  sendJson(200, body);
}

static void handleClaim() {
  String username = requestedUsername();
  String accountPassword = portal->arg("account_password");
  String accountConfirm = portal->arg("account_confirm");
  Serial.printf("Setup: account form submitted for \"%s\"\n", username.c_str());

  const char *error = setupAccountError(username, accountPassword, accountConfirm);
  if (error) {
    sendError(400, error, "account");
    return;
  }

  userStoreReset();
  apiKeyStoreReset();
  if (!userCreate(username, accountPassword, Role::Admin)) {
    sendError(500, "The admin account could not be saved.", "account");
    return;
  }

  pendingUser = username;
  pendingUser.toLowerCase();
  connectedIp = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String();
  state = State::Connected;
  closeAt = millis() + SUCCESS_MAX_WAIT_MS;
  Serial.printf("Setup: admin account \"%s\" created\n", username.c_str());
  sendJson(202, "{}");
}

static void handleSave() {
  if (!requireSetupNetwork()) return;
  if (state == State::Connecting || state == State::Connected) {
    sendError(409, "Setup is already in progress.");
    return;
  }
  // A setup request must also prove possession of the boot's USB-only credential.
  String code = portal->header(SETUP_CODE_HEADER);
  uint8_t supplied[SETUP_KEY_BYTES];
  if (code.length() != 2 * sizeof(supplied) || !fromHex(code.c_str(), supplied, sizeof(supplied)) ||
      !constantTimeEqual(supplied, setupKey, sizeof(supplied))) {
    sendError(403, "Enter the setup Wi-Fi password shown on the board's USB serial console.", "review");
    return;
  }
  if (accountOnly) {
    handleClaim();
    return;
  }
  if (networkOnlyAttempt && state != State::WifiReady) {
    sendError(409, "Connect to your Wi-Fi network before continuing.", "wifi");
    return;
  }

  String ssid = requestedSsid();
  bool typed = portal->arg("ssid_manual").length() > 0;
  String password = portal->arg("password");
  String username = requestedUsername();
  String accountPassword = portal->arg("account_password");
  String accountConfirm = portal->arg("account_confirm");
  Serial.printf("Setup: form submitted, network \"%s\" (%s), Wi-Fi password length %u, account \"%s\"\n", ssid.c_str(),
                typed ? "typed" : "chosen from list", (unsigned)password.length(), username.c_str());
  for (int i = 0; i < WiFi.scanComplete(); i++) {
    if (WiFi.SSID(i) != ssid) continue;
    Serial.printf("Setup:   candidate %s channel %d signal %d dBm security %d\n", WiFi.BSSIDstr(i).c_str(),
                  (int)WiFi.channel(i), (int)WiFi.RSSI(i), (int)WiFi.encryptionType(i));
  }

  const char *error = setupWifiError(ssid, password);
  if (error) {
    sendError(400, error, "wifi");
    return;
  }
  error = setupAccountError(username, accountPassword, accountConfirm);
  if (error) {
    sendError(400, error, "account");
    return;
  }

  if (state == State::WifiReady) {
    if (WiFi.status() != WL_CONNECTED || ssid != pendingSsid || WiFi.SSID() != pendingSsid) {
      sendError(409, "Connect to your Wi-Fi network before continuing.", "wifi");
      return;
    }
    pendingUser = username;
    pendingUser.toLowerCase();
    pendingAccountPassword = accountPassword;
    if (!finishSetup()) {
      sendError(500, failReason.c_str(), "account");
      return;
    }
    sendJson(202, "{}");
    return;
  }

  pendingSsid = ssid;
  pendingPassword = password;
  pendingUser = username;
  pendingUser.toLowerCase();
  pendingAccountPassword = accountPassword;
  networkOnlyAttempt = false;
  failReason = "";
  attemptGotIp = false;
  attemptFailReason = 0;
  state = State::Connecting;
  connectDeadline = millis() + CONNECT_TIMEOUT_MS;
  sendJson(202, "{}");
  WiFi.disconnect();
  WiFi.begin(pendingSsid.c_str(), pendingPassword.c_str());
  Serial.printf("Setup: trying to join \"%s\"\n", pendingSsid.c_str());
}

static void handleRetry() {
  if (!requireSetupNetwork()) return;
  if (state == State::Failed) state = State::Idle;
  portal->sendHeader("Cache-Control", "no-store");
  portal->send(204);
}

bool provisioningHandleNotFound(WebServer &server) {
  if (!provisioningOnSetupNetwork(server)) return false;
  server.sendHeader("Location", "http://" + apIp.toString() + "/setup");
  server.sendHeader("Cache-Control", "no-store");
  server.send(303);
  return true;
}

String provisioningNetworkName() {
  return apName();
}

bool provisioningOnSetupNetwork(WebServer &server) {
  return active && server.client().localIP() == apIp;
}

void provisioningRegister(WebServer &server) {
  portal = &server;
  server.on("/setup", HTTP_GET, handlePage);
  server.on("/setup/api/state", HTTP_GET, handleState);
  server.on("/setup/api/scan", HTTP_POST, handleScan);
  server.on("/setup/api/validate", HTTP_POST, handleValidate);
  server.on("/setup/api/connect", HTTP_POST, handleConnect);
  server.on("/setup/api/save", HTTP_POST, handleSave);
  server.on("/setup/api/retry", HTTP_POST, handleRetry);

  static const char *probes[] = {"/generate_204", "/gen_204", "/hotspot-detect.html", "/library/test/success.html",
                                 "/connecttest.txt", "/ncsi.txt", "/redirect", "/canonical.html", "/success.txt",
                                 "/check_network_status.txt"};
  for (const char *path : probes) {
    server.on(path, HTTP_ANY, [&server]() {
      if (!provisioningHandleNotFound(server)) server.send(404);
    });
  }
}

void provisioningSetup() {
  accountOnly = configHasWifi();
  if (accountOnly && userCount() > 0) return;

  if (!WiFi.mode(WIFI_AP_STA)) {
    Serial.println("Could not enable setup Wi-Fi. Restart the board to try again.");
    return;
  }
  randomBytes(setupKey, sizeof(setupKey));
  const String setupPassword = toHex(setupKey, sizeof(setupKey));
  String name = apName();
  if (setupPassword.length() != 2 * sizeof(setupKey) || !WiFi.softAP(name.c_str(), setupPassword.c_str())) {
    memset(setupKey, 0, sizeof(setupKey));
    WiFi.mode(WIFI_STA);
    Serial.println("Could not start the secured setup network. Restart the board to try again.");
    return;
  }
  WiFi.setAutoReconnect(false);
  WiFi.onEvent(onAttemptEvent);
  apIp = WiFi.softAPIP();

  dns.start(DNS_PORT, "*", apIp);
  if (!accountOnly) startScan();
  openedAt = millis();

  active = true;
  Serial.printf("Setup network \"%s\" at %s\n", name.c_str(), apIp.toString().c_str());
  Serial.printf("Temporary setup Wi-Fi password: %s\n", setupPassword.c_str());
}

static void closeSetupNetwork() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  active = false;
  memset(setupKey, 0, sizeof(setupKey));
  Serial.println("Setup network closed");
  if (configHasWifi()) wifiStartStation();
}

void provisioningLoop() {
  if (!active) return;

  dns.processNextRequest();

  bool idle = state == State::Idle || state == State::Failed || state == State::WifiReady;
  if (idle && WiFi.softAPgetStationNum() == 0 && (uint32_t)(millis() - openedAt) >= SETUP_WINDOW_MS) {
    Serial.println("Setup window ended; restart the board to open it again");
    closeSetupNetwork();
    return;
  }

  if (state == State::Connecting) {
    if (attemptGotIp) {
      connectedIp = WiFi.localIP().toString();
      if (networkOnlyAttempt) state = State::WifiReady;
      else finishSetup();
    } else if (attemptFailReason || (int32_t)(millis() - connectDeadline) >= 0) {
      failReason = attemptFailReason ? failureText(attemptFailReason) : "no response in time.";
      Serial.printf("Setup: failed to join \"%s\" (%s reason %u)\n", pendingSsid.c_str(), failReason.c_str(),
                    (unsigned)attemptFailReason);
      pendingAccountPassword = "";
      state = State::Failed;
      WiFi.disconnect();
    }
  }

  if (state == State::WifiReady && WiFi.status() != WL_CONNECTED) {
    failReason = "the Wi-Fi connection was lost. Select the network to reconnect.";
    pendingPassword = "";
    state = State::Failed;
  }

  if (state == State::Connected && (int32_t)(millis() - closeAt) >= 0) closeSetupNetwork();
}
