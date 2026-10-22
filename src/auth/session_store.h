#pragma once

#include <Arduino.h>
#include "auth/user_store.h"

#ifndef SESSION_IDLE_MS
#define SESSION_IDLE_MS (30UL * 60UL * 1000UL)
#endif
#ifndef SESSION_MAX_AGE_MS
#define SESSION_MAX_AGE_MS (12UL * 60UL * 60UL * 1000UL)
#endif

static const size_t MAX_SESSIONS = 4;

// Sessions live in RAM only, so a reboot signs everyone out
String sessionCreate(const String &user, Role role);
// `refresh` counts the request as activity
bool sessionLookup(const String &token, String &user, Role &role, bool refresh = true);
bool sessionDestroy(const String &token);
void sessionDestroyUser(const String &user);
void sessionDestroyUserExcept(const String &user, const String &keepToken);
