#pragma once

#include <stdint.h>

#include "device/hold_tracker.h"

// Watches the BOOT button while the firmware runs (holding it at power-up starts the flasher instead).
void recoveryButtonSetup();
void recoveryButtonLoop();

// Wipe accounts and API keys, or also the saved Wi-Fi settings, then restart into setup.
void recoveryResetAccounts();
void recoveryResetAll();
