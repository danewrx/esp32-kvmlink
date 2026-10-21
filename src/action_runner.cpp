#include "action_runner.h"

#include "action_log.h"

int runRequestedAction(const String &id, const String &client, uint32_t startMs, const Principal &who,
                       const Action *&action) {
  action = findAction(id.c_str());
  if (!action) {
    Serial.printf("API %s: unknown action '%s'\n", client.c_str(), id.c_str());
    logAdd(client.c_str(), id.c_str(), 404, millis() - startMs);
    return 404;
  }

  if (!who.allows(scopeForAction(*action))) {
    Serial.printf("API %s: %s forbidden for %s\n", client.c_str(), action->id, who.user.c_str());
    logAdd(client.c_str(), action->id, 403, millis() - startMs);
    return 403;
  }

  if (!runAction(*action)) {
    Serial.printf("API %s: %s failed, keyboard not connected\n", client.c_str(), action->id);
    logAdd(client.c_str(), action->id, 503, millis() - startMs);
    return 503;
  }

  Serial.printf("API %s: %s\n", client.c_str(), action->id);
  logAdd(client.c_str(), action->id, 200, millis() - startMs);
  return 200;
}

void recordUnauthorised(const String &client, uint32_t startMs) {
  Serial.printf("API %s: unauthorised\n", client.c_str());
  logAdd(client.c_str(), "", 401, millis() - startMs);
}
