#pragma once

#include <Arduino.h>
#include "kvm/actions.h"
#include "auth/auth.h"

// Runs the requested action, logs the outcome and returns the HTTP status:
// 200 typed, 403 not allowed for this credential, 404 unknown id, 503 keyboard not mounted.
// `action` is set unless 404.
int runRequestedAction(const String &id, const String &client, uint32_t startMs, const Principal &who,
                       const Action *&action);

void recordUnauthorised(const String &client, uint32_t startMs);
