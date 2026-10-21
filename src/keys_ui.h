#pragma once

#include <WebServer.h>

// Dashboard fragments for API keys: /ui/keys/list, /ui/keys/form, POST /ui/keys, DELETE /ui/keys/<id>.
void keysUiRegister(WebServer &server);
