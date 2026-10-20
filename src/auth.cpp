#include "auth.h"

#include "config.h"

static bool constantTimeEquals(const String &given, const String &expected) {
  uint8_t diff = given.length() != expected.length();
  for (size_t i = 0; i < expected.length(); i++) {
    char g = i < given.length() ? given[i] : 0;
    diff |= g ^ expected[i];
  }
  return diff == 0;
}

bool isAuthorised(WebServer &server) {
  static const String expected = String("Bearer ") + API_TOKEN;
  return constantTimeEquals(server.header("Authorization"), expected);
}
