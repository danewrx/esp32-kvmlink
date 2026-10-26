#include "http/kvm_api.h"

#include "core/action_log.h"
#include "core/config_store.h"
#include "core/json_util.h"
#include "auth/auth.h"
#include "kvm/profiles.h"

static WebServer *web = nullptr;

static void sendJson(int status, const String &body) {
  web->sendHeader("Cache-Control", "no-store");
  web->send(status, "application/json; charset=utf-8", body);
}

static void appendProfile(String &out, const KvmProfile &profile) {
  out += "{\"id\":\"";
  appendJsonEscaped(out, profile.id);
  out += "\",\"name\":\"";
  appendJsonEscaped(out, profile.name);
  out += "\",\"brand\":\"";
  appendJsonEscaped(out, profile.brand);
  out += "\",\"model\":\"";
  appendJsonEscaped(out, profile.model);
  out += "\",\"image\":\"";
  appendJsonEscaped(out, profile.image);
  out += "\",\"brandLogo\":\"";
  appendJsonEscaped(out, profile.brandLogo);
  out += "\"}";
}

static String stateJson() {
  String body = "{\"active\":";
  appendProfile(body, kvmProfile());
  body += ",\"profiles\":[";
  for (size_t i = 0; i < kvmProfileCount(); i++) {
    if (i) body += ',';
    appendProfile(body, kvmProfileAt(i));
  }
  body += "]}";
  return body;
}

static void handleGet() {
  int denied = authorise(*web, 0);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }
  sendJson(200, stateJson());
}

static void handleSelect() {
  const uint32_t startMs = millis();
  Principal who;
  int denied = authoriseSession(*web, &who);
  if (denied) {
    sendJson(denied, jsonError(denied == 401 ? "unauthorised" : "forbidden"));
    return;
  }

  String id = web->arg("profile");
  id.trim();
  if (!kvmProfileById(id.c_str())) {
    sendJson(404, jsonError("no such KVM"));
    return;
  }

  String client = web->client().remoteIP().toString();
  if (id != kvmProfile().id) {
    String previous = kvmProfile().id;
    kvmSelectProfile(id.c_str());
    if (!configSetKvmProfile(id)) {
      kvmSelectProfile(previous.c_str());
      sendJson(500, jsonError("the choice could not be saved"));
      return;
    }
    Serial.printf("API %s: %s switched the KVM to %s\n", client.c_str(), who.user.c_str(), id.c_str());
    logAdd(client.c_str(), "kvm:select", 200, millis() - startMs, who.user.c_str(), LogWho::User);
  }
  sendJson(200, stateJson());
}

void kvmApiRegister(WebServer &server) {
  web = &server;
  server.on("/api/kvm", HTTP_GET, handleGet);
  server.on("/api/kvm", HTTP_PUT, handleSelect);
}
