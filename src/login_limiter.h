#pragma once

#include <stdint.h>

#ifndef LOGIN_MAX_FAILURES
#define LOGIN_MAX_FAILURES 5
#endif
#ifndef LOGIN_LOCK_BASE_S
#define LOGIN_LOCK_BASE_S 60
#endif
#ifndef LOGIN_LOCK_MAX_S
#define LOGIN_LOCK_MAX_S 900
#endif
#ifndef LOGIN_GLOBAL_MAX
#define LOGIN_GLOBAL_MAX 20
#endif
#ifndef LOGIN_GLOBAL_WINDOW_S
#define LOGIN_GLOBAL_WINDOW_S 60
#endif

// Seconds the caller must wait before trying again, or 0 if the attempt is allowed
// Call before hashing
uint32_t loginRetryAfter(uint32_t ip);

void loginFailed(uint32_t ip);
void loginSucceeded(uint32_t ip);
