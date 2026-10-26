#include "http/web_ui.h"

#include <Arduino.h>
#include "net/provisioning.h"

#define EMBEDDED(name) \
  extern "C" const uint8_t _binary_web_##name##_start[]; \
  extern "C" const uint8_t _binary_web_##name##_end[]

EMBEDDED(index_html);
EMBEDDED(login_html);
EMBEDDED(kvm_js);
EMBEDDED(login_js);
EMBEDDED(backdrop_js);
EMBEDDED(style_css);
EMBEDDED(theme_js);
EMBEDDED(app_js);
EMBEDDED(dashboard_js);
EMBEDDED(keys_js);
EMBEDDED(kvm_panel_js);
EMBEDDED(setup_js);

struct Asset {
  const char *path;
  const char *contentType;
  const uint8_t *start;
  const uint8_t *end;
};

static const Asset ASSETS[] = {
  {"/assets/theme.js",     "text/javascript; charset=utf-8", _binary_web_theme_js_start,       _binary_web_theme_js_end},
  {"/",                    "text/html; charset=utf-8",       _binary_web_index_html_start,     _binary_web_index_html_end},
  {"/login",               "text/html; charset=utf-8",       _binary_web_login_html_start,     _binary_web_login_html_end},
  {"/assets/kvm.js",       "text/javascript; charset=utf-8", _binary_web_kvm_js_start,         _binary_web_kvm_js_end},
  {"/assets/login.js",     "text/javascript; charset=utf-8", _binary_web_login_js_start,       _binary_web_login_js_end},
  {"/assets/backdrop.js",  "text/javascript; charset=utf-8", _binary_web_backdrop_js_start,    _binary_web_backdrop_js_end},
  {"/assets/style.css",    "text/css; charset=utf-8",        _binary_web_style_css_start,      _binary_web_style_css_end},
  {"/assets/app.js",       "text/javascript; charset=utf-8", _binary_web_app_js_start,         _binary_web_app_js_end},
  {"/assets/dashboard.js", "text/javascript; charset=utf-8", _binary_web_dashboard_js_start,   _binary_web_dashboard_js_end},
  {"/assets/keys.js",      "text/javascript; charset=utf-8", _binary_web_keys_js_start,        _binary_web_keys_js_end},
  {"/assets/kvm-panel.js", "text/javascript; charset=utf-8", _binary_web_kvm_panel_js_start,   _binary_web_kvm_panel_js_end},
  {"/assets/setup.js",     "text/javascript; charset=utf-8", _binary_web_setup_js_start,       _binary_web_setup_js_end},
};

static WebServer *web = nullptr;

static void serveAsset(const Asset &asset) {
  bool isPage = strcmp(asset.path, "/") == 0 || strcmp(asset.path, "/login") == 0;
  if (isPage && provisioningActive()) {
    web->sendHeader("Location", "/setup");
    web->send(303);
    return;
  }
  web->sendHeader("Cache-Control", "no-cache");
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
