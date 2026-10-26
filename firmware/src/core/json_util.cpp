#include "core/json_util.h"

void appendJsonEscaped(String &out, const char *s) {
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c < 0x20) {
      char buf[7];
      snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
      out += buf;
    } else {
      out += c;
    }
  }
}

String jsonError(const char *error, const char *message) {
  String text;
  if (message) {
    text = message;
  } else {
    text = error;
    if (text.length()) text.setCharAt(0, toupper((unsigned char)text[0]));
    char last = text.length() ? text[text.length() - 1] : '.';
    if (last != '.' && last != '!' && last != '?') text += '.';
  }
  String body = "{\"error\":\"";
  appendJsonEscaped(body, error);
  body += "\",\"message\":\"";
  appendJsonEscaped(body, text.c_str());
  body += "\"}";
  return body;
}
