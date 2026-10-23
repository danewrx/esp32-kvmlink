#pragma once

#include <sdkconfig.h>

// Everything that differs between boards lives in boards/<name>.h, picked by the environment in platformio.ini.

#define BOARD_LED_NONE 0  // no status LED
#define BOARD_LED_RGB  1  // addressable RGB LED (WS2812), driven with neopixelWrite
#define BOARD_LED_GPIO 2  // plain on/off LED: lit for any colour

#ifndef BOARD_HEADER
#error "No board selected. Build one of the board environments in platformio.ini."
#endif
#include BOARD_HEADER

#if !(CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3)
#error "This firmware acts as a USB keyboard, which needs a chip with a USB device port: ESP32-S2 or ESP32-S3."
#endif

#ifndef BOARD_NAME
#error "The board file must define BOARD_NAME."
#endif
#ifndef BOARD_BOOT_BUTTON_GPIO
#error "The board file must define BOARD_BOOT_BUTTON_GPIO, the button used for recovery."
#endif

#ifndef BOARD_BOOT_BUTTON_NAME
#define BOARD_BOOT_BUTTON_NAME "BOOT"  // as printed on the board
#endif
#ifndef BOARD_STATUS_LED_KIND
#define BOARD_STATUS_LED_KIND BOARD_LED_NONE
#endif
#ifndef BOARD_STATUS_LED_ACTIVE_LOW
#define BOARD_STATUS_LED_ACTIVE_LOW 0
#endif
#ifndef BOARD_HAS_DISPLAY
#define BOARD_HAS_DISPLAY 0
#endif
