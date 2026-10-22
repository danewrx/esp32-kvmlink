#pragma once

// HTTP API and dashboard. Call apiSetup() once, then apiLoop() from loop().
// Requests are handled one at a time; overlapping ones queue in the TCP stack.
void apiSetup();
void apiLoop();
