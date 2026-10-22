#include "net/net_services.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <lwip/netif.h>
#include "core/config.h"

static const char *HOSTNAME = "kvm";

// Some networks drop near-full-size Wi-Fi frames, which stalls anything larger than one TCP packet.
static const uint16_t MAX_FRAME_BYTES = 1100;

static volatile bool mdnsRestartPending = false;

static void onWifiEvent(arduino_event_id_t event) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) mdnsRestartPending = true;
}

static void capSegmentSize() {
  struct netif *station = netif_find("st1");
  if (!station) station = netif_default;
  if (station && station->mtu > MAX_FRAME_BYTES) {
    station->mtu = MAX_FRAME_BYTES;
    Serial.printf("Network: frames capped at %u bytes\n", (unsigned)MAX_FRAME_BYTES);
  }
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
    capSegmentSize();
    mdnsStart();
    ntpStart();
  }
}
