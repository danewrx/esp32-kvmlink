#include "http/web_ui.h"
#include "project_asset.h"
#include "web_asset_cache.h"

#include <Arduino.h>
#include "net/provisioning.h"
#include "net/catalog_client.h"

#define EMBEDDED(name) \
  extern "C" const uint8_t _binary_web_##name##_start[]; \
  extern "C" const uint8_t _binary_web_##name##_end[]

EMBEDDED(index_html);
EMBEDDED(docs_html);
EMBEDDED(js_docs_docs_js);
EMBEDDED(js_docs_docs_core_js);
EMBEDDED(css_pages_docs_css);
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
EMBEDDED(images_logo_kvmlink_mark_svg);
EMBEDDED(images_kvm_tesmart_dks202_m24_jpg);
EMBEDDED(images_kvm_tesmart_dks203_m24_jpg);
EMBEDDED(js_dashboard_app_js);
EMBEDDED(js_dashboard_users_js);
EMBEDDED(js_dashboard_firmware_js);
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
  {"/docs", "text/html; charset=utf-8", _binary_web_docs_html_start, _binary_web_docs_html_end},
  {"/openapi.json", "application/json; charset=utf-8", OPENAPI_JSON, OPENAPI_JSON + sizeof(OPENAPI_JSON)},
  {"/assets/js/docs/docs-core.js", "text/javascript; charset=utf-8", _binary_web_js_docs_docs_core_js_start, _binary_web_js_docs_docs_core_js_end},
  {"/assets/js/docs/docs.js", "text/javascript; charset=utf-8", _binary_web_js_docs_docs_js_start, _binary_web_js_docs_docs_js_end},
  {"/assets/css/pages/docs.css", "text/css; charset=utf-8", _binary_web_css_pages_docs_css_start, _binary_web_css_pages_docs_css_end},
  {"/assets/js/shared/project-ui.js", "text/javascript; charset=utf-8", _binary_web_js_shared_project_ui_js_start, _binary_web_js_shared_project_ui_js_end},
  {"/project.json", "application/json; charset=utf-8", PROJECT_MANIFEST, PROJECT_MANIFEST + sizeof(PROJECT_MANIFEST)},
  {"/assets/js/shared/project.js", "text/javascript; charset=utf-8", _binary_web_js_shared_project_js_start, _binary_web_js_shared_project_js_end},
  {"/assets/js/vendor/qrcode.min.js", "text/javascript; charset=utf-8", _binary_web_js_vendor_qrcode_min_js_start, _binary_web_js_vendor_qrcode_min_js_end},
  {"/assets/images/brands/tesmart.png", "image/png", _binary_web_images_brands_tesmart_png_start, _binary_web_images_brands_tesmart_png_end},
  {"/assets/images/logo/kvmlink-mark.svg", "image/svg+xml", _binary_web_images_logo_kvmlink_mark_svg_start, _binary_web_images_logo_kvmlink_mark_svg_end},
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
  {"/assets/js/dashboard/users.js",       "text/javascript; charset=utf-8", _binary_web_js_dashboard_users_js_start,         _binary_web_js_dashboard_users_js_end},
  {"/assets/js/dashboard/firmware.js",       "text/javascript; charset=utf-8", _binary_web_js_dashboard_firmware_js_start,         _binary_web_js_dashboard_firmware_js_end},
  {"/assets/js/dashboard/dashboard.js", "text/javascript; charset=utf-8", _binary_web_js_dashboard_dashboard_js_start,   _binary_web_js_dashboard_dashboard_js_end},
  {"/assets/js/dashboard/keys.js",      "text/javascript; charset=utf-8", _binary_web_js_dashboard_keys_js_start,        _binary_web_js_dashboard_keys_js_end},
  {"/assets/js/dashboard/kvm-panel.js", "text/javascript; charset=utf-8", _binary_web_js_dashboard_kvm_panel_js_start,   _binary_web_js_dashboard_kvm_panel_js_end},
  {"/assets/js/setup/setup.js",     "text/javascript; charset=utf-8", _binary_web_js_setup_setup_js_start,       _binary_web_js_setup_setup_js_end},
};

static WebServer *web = nullptr;

static bool acceptsGzip() {
  String encodings = web->header("Accept-Encoding");
  while (encodings.length()) {
    int comma = encodings.indexOf(',');
    String option = comma < 0 ? encodings : encodings.substring(0, comma);
    encodings = comma < 0 ? String() : encodings.substring(comma + 1);
    int semicolon = option.indexOf(';');
    String name = semicolon < 0 ? option : option.substring(0, semicolon);
    name.trim();
    if (!name.equalsIgnoreCase("gzip")) continue;
    if (semicolon < 0) return true;
    String parameters = option.substring(semicolon + 1);
    parameters.trim();
    return !parameters.startsWith("q=") || parameters.substring(2).toFloat() > 0;
  }
  return false;
}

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
  for (const WebAssetCache &cached : WEB_ASSET_CACHE) {
    if (strcmp(cached.path, asset.path) != 0) continue;
    web->sendHeader("ETag", cached.etag);
    if (cached.gzip) web->sendHeader("Vary", "Accept-Encoding");
    String requested = web->header("If-None-Match");
    if (requested == "*" || requested.indexOf(cached.etag) >= 0) {
      web->send(304);
      return;
    }
    if (cached.gzip && acceptsGzip()) {
      web->sendHeader("Content-Encoding", "gzip");
      web->send_P(200, asset.contentType, (PGM_P)cached.gzip, cached.size);
      return;
    }
    break;
  }
  web->send_P(200, asset.contentType, (PGM_P)asset.start, asset.end - asset.start);
}

void webUiRegister(WebServer &server) {
  web = &server;
  for (const char *path : {"/docs/", "/swagger"}) {
    server.on(path, HTTP_GET, []() { web->sendHeader("Location", "/docs"); web->send(302); });
  }
  for (const Asset &asset : ASSETS) {
    server.on(asset.path, HTTP_GET, [&asset]() { serveAsset(asset); });
  }
}
