#include "html_template.h"

#include <string.h>
#include "html_escape.h"

typedef std::initializer_list<TemplateVar> Vars;

static const TemplateVar *lookup(const Vars &vars, const String &name) {
  for (const TemplateVar &v : vars) {
    if (name == v.name) return &v;
  }
  return nullptr;
}

static const char *find(const char *p, const char *end, const char *needle) {
  size_t n = strlen(needle);
  for (; (size_t)(end - p) >= n; p++) {
    if (memcmp(p, needle, n) == 0) return p;
  }
  return nullptr;
}

static void render(String &out, const char *p, const char *end, const Vars &vars) {
  while (p < end) {
    const char *open = find(p, end, "{{");
    const char *close = open ? find(open + 2, end, "}}") : nullptr;
    if (!close) {
      out.concat(p, end - p);
      return;
    }
    out.concat(p, open - p);

    String tag;
    tag.concat(open + 2, close - open - 2);
    p = close + 2;

    char kind = tag[0];
    if (kind == '#' || kind == '^') {
      String name = tag.substring(1);
      const char *last = find(p, end, ("{{/" + name + "}}").c_str());
      if (!last) return;
      const TemplateVar *v = lookup(vars, name);
      bool present = v && v->value.length();
      if (present == (kind == '#')) render(out, p, last, vars);
      p = last + name.length() + 5;
    } else if (kind == '&') {
      const TemplateVar *v = lookup(vars, tag.substring(1));
      if (v) out += v->value;
    } else {
      const TemplateVar *v = lookup(vars, tag);
      if (v) appendHtmlEscaped(out, v->value.c_str());
    }
  }
}

String renderTemplate(const uint8_t *start, const uint8_t *end, Vars vars) {
  String out;
  out.reserve((end - start) + 256);
  render(out, reinterpret_cast<const char *>(start), reinterpret_cast<const char *>(end), vars);
  return out;
}
