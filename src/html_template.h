#pragma once

#include <Arduino.h>
#include <initializer_list>

struct TemplateVar {
  const char *name;
  String value;
};

// {{name}} is HTML-escaped, {{&name}} is inserted as is, and {{#name}}...{{/name}} / {{^name}}...{{/name}}
// keep their content when the value is non-empty / empty. Unknown names are empty.
String renderTemplate(const uint8_t *start, const uint8_t *end, std::initializer_list<TemplateVar> vars);
