#include "html_escape.h"

void appendHtmlEscaped(String &out, const char *text) {
  for (; *text; text++) {
    switch (*text) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += *text;
    }
  }
}
