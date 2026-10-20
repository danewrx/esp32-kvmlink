#include "net_services.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include "api_server.h"

static const char *HOSTNAME = "kvm";

static volatile bool mdnsRestartPending = false;

static void onWifiEvent(arduino_event_id_t event) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) mdnsRestartPending = true;
}

static void ntpStart() {
  configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
}

static void mdnsStart() {
  MDNS.end(); 
  if (!MDNS.begin(HOSTNAME)) {
    Serial.println("mDNS failed to start");
    return;
  }
  MDNS.addService("http", "tcp", HTTP_PORT);
  Serial.printf("mDNS: %s.local (_http._tcp on %u)\n", HOSTNAME, HTTP_PORT);
}

void netServicesSetup() {
  WiFi.setHostname(HOSTNAME);
  WiFi.onEvent(onWifiEvent);
}

void netServicesLoop() {
  // Start from loop(), not the event callback
  if (mdnsRestartPending) {
    mdnsRestartPending = false;
    mdnsStart();
    ntpStart();
  }
}
