#pragma once

#include <WebServer.h>

// GET /api/kvm (any credential), PUT /api/kvm (admin session): the KVM models this firmware knows and the one in use.
void kvmApiRegister(WebServer &server);
