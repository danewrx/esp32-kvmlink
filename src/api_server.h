#pragma once

#include <stdint.h>

// HTTP API and dashboard. Call apiSetup() once, then apiLoop() from loop().
// Requests are handled one at a time; overlapping ones queue in the TCP stack.
static const uint16_t HTTP_PORT = 80;

void apiSetup();
void apiLoop();
