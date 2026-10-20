#pragma once

// Reboots the board if loop() stops returning (a hang in Wi-Fi, TCP or USB code).
// Call watchdogSetup() once at the end of setup(); loop() is then fed automatically.
void watchdogSetup();

// Logs why the board last reset (power-on, watchdog, panic, ...).
void logResetReason();
