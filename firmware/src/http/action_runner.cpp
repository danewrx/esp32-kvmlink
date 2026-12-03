#include "http/action_runner.h"

#include "core/action_log.h"
#include "kvm/driver.h"

int runRequestedAction(const String &id, const String &client, uint32_t startMs, const Principal &who,
                       const Action *&action) {
  const KvmProfile *profile = who.profile();
  action = profile ? findAction(*profile, id.c_str()) : nullptr;
  if (!action) {
    Serial.printf("API %s: unknown action '%s'\n", client.c_str(), id.c_str());
    logAdd(client.c_str(), id.c_str(), 404, millis() - startMs, who.user.c_str(), who.viaKey ? LogWho::Key : LogWho::User);
    return 404;
  }

  if (!who.allows(action->scope)) {
    Serial.printf("API %s: %s forbidden for %s\n", client.c_str(), action->id, who.user.c_str());
    logAdd(client.c_str(), action->id, 403, millis() - startMs, who.user.c_str(), who.viaKey ? LogWho::Key : LogWho::User);
    return 403;
  }

  if (!kvmRun(*profile, *action)) {
    Serial.printf("API %s: %s failed, keyboard not connected\n", client.c_str(), action->id);
    logAdd(client.c_str(), action->id, 503, millis() - startMs, who.user.c_str(), who.viaKey ? LogWho::Key : LogWho::User);
    return 503;
  }

  Serial.printf("API %s: %s\n", client.c_str(), action->id);
  logAdd(client.c_str(), action->id, 200, millis() - startMs, who.user.c_str(), who.viaKey ? LogWho::Key : LogWho::User);
  return 200;
}

void recordUnauthorised(const String &client, uint32_t startMs) {
  Serial.printf("API %s: unauthorised\n", client.c_str());
  logAdd(client.c_str(), "", 401, millis() - startMs);
}
