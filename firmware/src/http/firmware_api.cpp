#include "http/firmware_api.h"

#include <WebServer.h>
#include "auth/auth.h"
#include "core/json_util.h"
#include "net/firmware_update.h"

namespace {
void send(WebServer &web, int status, const String &body) {
  web.sendHeader("Cache-Control", "no-store");
  web.send(status, "application/json; charset=utf-8", body);
}

bool requireAdmin(WebServer &web) {
  int denied = authoriseAdmin(web);
  if (!denied) return true;
  send(web, denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
  return false;
}

void status(WebServer &web, int code) {
  String json;
  firmwareUpdateStatus(json);
  send(web, code, json);
}

void start(WebServer &web, FirmwareJob job) {
  if (!requireAdmin(web)) return;
  String message;
  if (!firmwareUpdateStart(job, web.arg("version"), message)) {
    send(web, 409, jsonError("firmware operation unavailable", message.c_str()));
    return;
  }
  status(web, 202);
}
}  // namespace

void firmwareApiRegister(WebServer &server) {
  server.on("/api/firmware", HTTP_GET, [&server]() { if (requireAdmin(server)) status(server, 200); });
  server.on("/api/firmware/check", HTTP_POST, [&server]() { start(server, FirmwareJob::Check); });
  server.on("/api/firmware/install", HTTP_POST, [&server]() { start(server, FirmwareJob::Install); });
  server.on("/api/firmware/automatic", HTTP_PUT, [&server]() {
    if (!requireAdmin(server)) return;
    String enabled = server.arg("enabled");
    if (enabled != "true" && enabled != "false") {
      send(server, 400, jsonError("invalid preference", "Set enabled to true or false."));
      return;
    }
    String message;
    if (!firmwareUpdateSetAutomatic(enabled == "true", message)) {
      send(server, 409, jsonError("preference unavailable", message.c_str()));
      return;
    }
    status(server, 200);
  });
}
