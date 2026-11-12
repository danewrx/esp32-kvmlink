#include "http/web_ui.h"
#include "project_asset.h"

#include <Arduino.h>
#include "net/provisioning.h"
#include "net/catalog_client.h"

#define EMBEDDED(name) \
  extern "C" const uint8_t _binary_web_##name##_start[]; \
  extern "C" const uint8_t _binary_web_##name##_end[]

EMBEDDED(index_html);
EMBEDDED(login_html);
EMBEDDED(js_shared_kvm_js);
EMBEDDED(js_auth_login_js);
EMBEDDED(js_shared_backdrop_js);
EMBEDDED(css_shared_base_css);
EMBEDDED(css_pages_dashboard_css);
EMBEDDED(css_pages_login_css);
EMBEDDED(css_pages_setup_css);
EMBEDDED(css_shared_controls_css);
EMBEDDED(js_shared_theme_js);
EMBEDDED(js_shared_project_ui_js);
EMBEDDED(js_shared_project_js);
EMBEDDED(js_vendor_qrcode_min_js);
EMBEDDED(images_brands_tesmart_png);
EMBEDDED(images_kvm_tesmart_dks202_m24_jpg);
EMBEDDED(images_kvm_tesmart_dks203_m24_jpg);
EMBEDDED(js_dashboard_app_js);
EMBEDDED(js_dashboard_dashboard_js);
EMBEDDED(js_dashboard_keys_js);
EMBEDDED(js_dashboard_kvm_panel_js);
EMBEDDED(js_setup_setup_js);

struct Asset {
  const char *path;
  const char *contentType;
  const uint8_t *start;
  const uint8_t *end;
};

static const Asset ASSETS[] = {
  {"/assets/js/shared/project-ui.js", "text/javascript; charset=utf-8", _binary_web_js_shared_project_ui_js_start, _binary_web_js_shared_project_ui_js_end},
  {"/project.json", "application/json; charset=utf-8", PROJECT_MANIFEST, PROJECT_MANIFEST + sizeof(PROJECT_MANIFEST)},
  {"/assets/js/shared/project.js", "text/javascript; charset=utf-8", _binary_web_js_shared_project_js_start, _binary_web_js_shared_project_js_end},
  {"/assets/js/vendor/qrcode.min.js", "text/javascript; charset=utf-8", _binary_web_js_vendor_qrcode_min_js_start, _binary_web_js_vendor_qrcode_min_js_end},
  {"/assets/images/brands/tesmart.png", "image/png", _binary_web_images_brands_tesmart_png_start, _binary_web_images_brands_tesmart_png_end},
  {"/assets/images/kvm/tesmart/dks202-m24.jpg", "image/jpeg", _binary_web_images_kvm_tesmart_dks202_m24_jpg_start, _binary_web_images_kvm_tesmart_dks202_m24_jpg_end},
  {"/assets/images/kvm/tesmart/dks203-m24.jpg", "image/jpeg", _binary_web_images_kvm_tesmart_dks203_m24_jpg_start, _binary_web_images_kvm_tesmart_dks203_m24_jpg_end},
  {"/assets/js/shared/theme.js",     "text/javascript; charset=utf-8", _binary_web_js_shared_theme_js_start,       _binary_web_js_shared_theme_js_end},
  {"/",                    "text/html; charset=utf-8",       _binary_web_index_html_start,     _binary_web_index_html_end},
  {"/login",               "text/html; charset=utf-8",       _binary_web_login_html_start,     _binary_web_login_html_end},
  {"/assets/js/shared/kvm.js",       "text/javascript; charset=utf-8", _binary_web_js_shared_kvm_js_start,         _binary_web_js_shared_kvm_js_end},
  {"/assets/js/auth/login.js",     "text/javascript; charset=utf-8", _binary_web_js_auth_login_js_start,       _binary_web_js_auth_login_js_end},
  {"/assets/js/shared/backdrop.js",  "text/javascript; charset=utf-8", _binary_web_js_shared_backdrop_js_start,    _binary_web_js_shared_backdrop_js_end},
  {"/assets/css/shared/base.css", "text/css; charset=utf-8", _binary_web_css_shared_base_css_start, _binary_web_css_shared_base_css_end},
  {"/assets/css/pages/dashboard.css", "text/css; charset=utf-8", _binary_web_css_pages_dashboard_css_start, _binary_web_css_pages_dashboard_css_end},
  {"/assets/css/pages/login.css", "text/css; charset=utf-8", _binary_web_css_pages_login_css_start, _binary_web_css_pages_login_css_end},
  {"/assets/css/pages/setup.css", "text/css; charset=utf-8", _binary_web_css_pages_setup_css_start, _binary_web_css_pages_setup_css_end},
  {"/assets/css/shared/controls.css", "text/css; charset=utf-8", _binary_web_css_shared_controls_css_start, _binary_web_css_shared_controls_css_end},
  {"/assets/js/dashboard/app.js",       "text/javascript; charset=utf-8", _binary_web_js_dashboard_app_js_start,         _binary_web_js_dashboard_app_js_end},
  {"/assets/js/dashboard/dashboard.js", "text/javascript; charset=utf-8", _binary_web_js_dashboard_dashboard_js_start,   _binary_web_js_dashboard_dashboard_js_end},
  {"/assets/js/dashboard/keys.js",      "text/javascript; charset=utf-8", _binary_web_js_dashboard_keys_js_start,        _binary_web_js_dashboard_keys_js_end},
  {"/assets/js/dashboard/kvm-panel.js", "text/javascript; charset=utf-8", _binary_web_js_dashboard_kvm_panel_js_start,   _binary_web_js_dashboard_kvm_panel_js_end},
  {"/assets/js/setup/setup.js",     "text/javascript; charset=utf-8", _binary_web_js_setup_setup_js_start,       _binary_web_js_setup_setup_js_end},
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
                  "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self' https://api.github.com; img-src 'self' https: http:; "
                  "base-uri 'none'; form-action 'none'; frame-ancestors 'none'");
  web->send_P(200, asset.contentType, (PGM_P)asset.start, asset.end - asset.start);
}

void webUiRegister(WebServer &server) {
  web = &server;
  for (const Asset &asset : ASSETS) {
    server.on(asset.path, HTTP_GET, [&asset]() { serveAsset(asset); });
  }
}
