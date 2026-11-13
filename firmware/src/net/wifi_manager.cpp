#include "net/wifi_manager.h"

#include <Arduino.h>
#include <WiFi.h>
#include "core/config_store.h"

static const uint32_t WIFI_BACKOFF_MIN_MS = 1000;
static const uint32_t WIFI_BACKOFF_MAX_MS = 30000;

static volatile bool wifiRetryPending = false;
static volatile uint32_t wifiRetryAt = 0;
static uint32_t wifiBackoffMs = WIFI_BACKOFF_MIN_MS;

static void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.printf("Wi-Fi connected: IP %s  RSSI %d dBm\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI());
      wifiBackoffMs = WIFI_BACKOFF_MIN_MS;
      wifiRetryPending = false;
      break;

    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      // Schedule the retry here; loop() performs it so this callback never blocks.
      Serial.printf("Wi-Fi disconnected (reason %u), retrying in %lu ms\n",
                    info.wifi_sta_disconnected.reason, (unsigned long)wifiBackoffMs);
      wifiRetryAt = millis() + wifiBackoffMs;
      wifiRetryPending = true;
      wifiBackoffMs = min(wifiBackoffMs * 2, WIFI_BACKOFF_MAX_MS);
      break;

    default:
      break;
  }
}

static void wifiBegin() {
  WiFi.begin(configWifiSsid().c_str(), configWifiPass().c_str());
}

void wifiSetup() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);  // brings up the TCP/IP stack
  WiFi.setSleep(false);  // USB-powered: keep Wi-Fi awake for responsive HTTP requests

  if (!configHasWifi()) {
    Serial.println("No Wi-Fi network configured");
    return;
  }

  wifiStartStation();
}

void wifiStartStation() {
  static bool configured = false;
  if (!configured) {
    configured = true;
    WiFi.setAutoReconnect(false);                   // backoff is handled in loop()
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // scan everything, then...
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);  // join the strongest AP
    WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);        // WPA2 or better (WPA3 if negotiated)
    WiFi.onEvent(onWifiEvent);
  }

  if (WiFi.status() == WL_CONNECTED) return;

  Serial.printf("Connecting to %s\n", configWifiSsid().c_str());
  wifiBegin();
}

void wifiLoop() {
  if (wifiRetryPending && (int32_t)(millis() - wifiRetryAt) >= 0) {
    wifiRetryPending = false;
    wifiBegin();
  }
}
