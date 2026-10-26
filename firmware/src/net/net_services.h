#pragma once

// Network services that depend on having an IP: mDNS (kvm.local).
// Call netServicesSetup() once, then netServicesLoop() from loop().
void netServicesSetup();
void netServicesLoop();
