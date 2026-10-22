#pragma once

#include <stdint.h>

// The board's status LED. A plain on/off LED lights for any non-zero colour, and a board without one ignores it.
void statusLedSetup();
void statusLedSet(uint8_t r, uint8_t g, uint8_t b);
