#pragma once

// Joins the configured Wi-Fi network and keeps it joined, retrying with
// exponential backoff. Call wifiSetup() once, then wifiLoop() from loop().
void wifiSetup();
void wifiLoop();

// Starts managing the station connection once credentials exist. Safe to call when already connected.
void wifiStartStation();
