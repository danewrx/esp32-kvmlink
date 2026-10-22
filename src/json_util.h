#pragma once

#include <Arduino.h>

void appendJsonEscaped(String &out, const char *s);

// {"error": <error>, "message": <message>}. Without a message, the error is capitalised and ends with a full stop.
String jsonError(const char *error, const char *message = nullptr);
