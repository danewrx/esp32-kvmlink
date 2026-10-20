#pragma once

#include <stdint.h>

// HTTP API on port 8080. Call apiSetup() once, then apiLoop() from loop().
// Requests are handled one at a time; overlapping ones queue in the TCP stack.
static const uint16_t API_PORT = 8080;

void apiSetup();
void apiLoop();
