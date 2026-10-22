#include "device/status_led.h"

#include <Arduino.h>
#include "core/board.h"

#if BOARD_STATUS_LED_KIND != BOARD_LED_NONE
static const uint8_t LED_PINS[] = BOARD_STATUS_LED_PINS;
#endif

void statusLedSetup() {
#if BOARD_STATUS_LED_KIND == BOARD_LED_GPIO
  for (uint8_t pin : LED_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, BOARD_STATUS_LED_ACTIVE_LOW ? HIGH : LOW);
  }
#endif
}

void statusLedSet(uint8_t r, uint8_t g, uint8_t b) {
#if BOARD_STATUS_LED_KIND == BOARD_LED_RGB
  for (uint8_t pin : LED_PINS) neopixelWrite(pin, r, g, b);
#elif BOARD_STATUS_LED_KIND == BOARD_LED_GPIO
  bool on = r || g || b;
  for (uint8_t pin : LED_PINS) digitalWrite(pin, on != (bool)BOARD_STATUS_LED_ACTIVE_LOW ? HIGH : LOW);
#else
  (void)r;
  (void)g;
  (void)b;
#endif
}
