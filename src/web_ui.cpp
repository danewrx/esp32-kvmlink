#include "web_ui.h"

#include <Arduino.h>

#define EMBEDDED(name) \
  extern "C" const uint8_t _binary_web_##name##_start[]; \
  extern "C" const uint8_t _binary_web_##name##_end[]

EMBEDDED(index_html);
EMBEDDED(style_css);
EMBEDDED(htmx_min_js);

struct Asset {
  const char *path;
  const char *contentType;
  const uint8_t *start;
  const uint8_t *end;
  const char *cacheControl;
};

static const Asset ASSETS[] = {
  {"/",                    "text/html; charset=utf-8",       _binary_web_index_html_start,   _binary_web_index_html_end,   "no-cache"},
  {"/assets/style.css",    "text/css; charset=utf-8",        _binary_web_style_css_start,    _binary_web_style_css_end,    "no-cache"},
  {"/assets/htmx.min.js",  "text/javascript; charset=utf-8", _binary_web_htmx_min_js_start,  _binary_web_htmx_min_js_end,  "public, max-age=86400"},
};

static WebServer *web = nullptr;

static void serveAsset(const Asset &asset) {
  web->sendHeader("Cache-Control", asset.cacheControl);
  web->sendHeader("X-Content-Type-Options", "nosniff");
  web->sendHeader("Referrer-Policy", "no-referrer");
  web->sendHeader("Content-Security-Policy",
                  "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                  "base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  web->send_P(200, asset.contentType, (PGM_P)asset.start, asset.end - asset.start);
}

void webUiRegister(WebServer &server) {
  web = &server;
  for (const Asset &asset : ASSETS) {
    server.on(asset.path, HTTP_GET, [&asset]() { serveAsset(asset); });
  }
}
