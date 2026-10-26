#pragma once

#define BOARD_NAME "ESP32-S3-DevKitC-1"

#define BOARD_BOOT_BUTTON_GPIO 0

// The RGB LED is on GPIO 48 on v1.0 boards and GPIO 38 on v1.1, so both are driven.
#define BOARD_STATUS_LED_KIND BOARD_LED_RGB
#define BOARD_STATUS_LED_PINS {48, 38}
