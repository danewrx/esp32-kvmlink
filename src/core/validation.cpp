#include "core/validation.h"

#include <ctype.h>

bool userNameValid(const String &name) {
  if (name.isEmpty() || name.length() > USER_NAME_MAX) return false;
  for (size_t i = 0; i < name.length(); i++) {
    char c = name[i];
    bool ok = isalnum((unsigned char)c) || c == '.' || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

bool passwordValid(const String &password) {
  return password.length() >= PASSWORD_MIN && password.length() <= PASSWORD_MAX;
}

bool apiKeyNameValid(const String &name) {
  const size_t length = name.length();
  if (length == 0 || length > KEY_NAME_MAX_BYTES) return false;

  size_t chars = 0;
  for (size_t i = 0; i < length;) {
    uint8_t c = name[i];
    size_t extra;
    if (c < 0x80) extra = 0;
    else if (c >= 0xC2 && c <= 0xDF) extra = 1;
    else if ((c & 0xF0) == 0xE0) extra = 2;
    else if (c >= 0xF0 && c <= 0xF4) extra = 3;
    else return false;

    if (i + extra >= length) return false;
    if (extra == 0 && (c < 0x20 || c == 0x7F)) return false;
    for (size_t j = 1; j <= extra; j++) {
      if (((uint8_t)name[i + j] & 0xC0) != 0x80) return false;
    }
    i += extra + 1;
    chars++;
  }
  return chars <= KEY_NAME_MAX_CHARS;
}
