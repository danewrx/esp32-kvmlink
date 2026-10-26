#include "core/validation.h"

#include <ctype.h>

bool catalogUrlNormalize(String &url) {
  url.trim();
  if (url.isEmpty() || url.length() > CATALOG_URL_MAX) return false;
  const char *text = url.c_str();
  size_t start;
  if (!strncmp(text, "https://", 8)) start = 8;
  else if (!strncmp(text, "http://", 7)) start = 7;
  else return false;
  for (size_t i = 0; i < url.length(); i++) {
    unsigned char c = text[i];
    if (c <= 32 || c >= 127 || strchr("\\\"<>?#@", c)) return false;
    if (c == '%' && (!text[i + 1] || !isxdigit(text[i + 1]) || !text[i + 2] || !isxdigit(text[i + 2]))) return false;
  }
  size_t hostEnd = start;
  while (text[hostEnd] && text[hostEnd] != '/' && text[hostEnd] != ':') hostEnd++;
  if (hostEnd == start || hostEnd - start > 253) return false;
  size_t label = start;
  for (size_t i = start; i <= hostEnd; i++) {
    if (i == hostEnd || text[i] == '.') {
      if (i == label || i - label > 63 || text[label] == '-' || text[i - 1] == '-') return false;
      label = i + 1;
    } else if (!isalnum((unsigned char)text[i]) && text[i] != '-') return false;
  }
  size_t path = hostEnd;
  if (text[path] == ':') {
    unsigned port = 0;
    size_t first = ++path;
    while (text[path] >= '0' && text[path] <= '9') {
      port = port * 10 + text[path++] - '0';
      if (port > 65535) return false;
    }
    if (path == first || !port) return false;
  }
  if (text[path] && text[path] != '/') return false;
  for (size_t i = path; text[i];) {
    size_t end = i + 1;
    while (text[end] && text[end] != '/') end++;
    if ((end - i == 2 && text[i + 1] == '.') ||
        (end - i == 3 && text[i + 1] == '.' && text[i + 2] == '.')) return false;
    i = end;
  }
  if (url.length() >= 11 && url.substring(url.length() - 11) == "/index.json") url.remove(url.length() - 10);
  if (url[url.length() - 1] != '/') url += '/';
  return url.length() <= CATALOG_URL_MAX;
}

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
