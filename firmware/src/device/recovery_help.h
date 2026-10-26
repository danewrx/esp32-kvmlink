#pragma once

#include <Arduino.h>

// How to reset the accounts from the board itself, as JSON for the sign-in page. The wording follows this
// board's button, LED and hold times, so it stays true when those change.
String recoveryHelpJson(const String &setupNetwork);
