#include "core/watchdog.h"

#include <Arduino.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

// Longest legitimate pass through loop(): a key sequence where every USB report
// waits out its 1 s timeout is about 10 s, so allow comfortably more than that.
static const uint32_t WDT_TIMEOUT_S = 20;

void logResetReason() {
  const char *reason = "unknown";
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   reason = "power-on"; break;
    case ESP_RST_EXT:       reason = "external pin"; break;
    case ESP_RST_SW:        reason = "software reset"; break;
    case ESP_RST_PANIC:     reason = "panic/exception"; break;
    case ESP_RST_INT_WDT:   reason = "interrupt watchdog"; break;
    case ESP_RST_TASK_WDT:  reason = "task watchdog"; break;
    case ESP_RST_WDT:       reason = "other watchdog"; break;
    case ESP_RST_DEEPSLEEP: reason = "deep sleep wake"; break;
    case ESP_RST_BROWNOUT:  reason = "brownout"; break;
    default: break;
  }
  Serial.printf("Reset reason: %s\n", reason);
}

void watchdogSetup() {
  esp_err_t err = esp_task_wdt_init(WDT_TIMEOUT_S, true);  // true = reboot on timeout
  if (err != ESP_OK) Serial.printf("Watchdog: esp_task_wdt_init failed (%d)\n", err);
  enableLoopWDT();
  Serial.printf("Watchdog: loop task monitored, %lu s timeout\n", (unsigned long)WDT_TIMEOUT_S);
}
