#pragma once

#include <stdint.h>

#if __has_include("secrets.h")
#include "secrets.h"
#endif

static const uint16_t HTTP_PORT = 80;

// The setup network closes after this long if nobody is using it. Restart the board to open it again.
#ifndef SETUP_WINDOW_MS
#define SETUP_WINDOW_MS (15UL * 60UL * 1000UL)
#endif
