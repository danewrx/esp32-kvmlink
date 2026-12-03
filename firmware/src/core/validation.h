#pragma once

#include <Arduino.h>

static const size_t USER_NAME_MAX = 32;
static const size_t PASSWORD_MIN = 8;
static const size_t PASSWORD_MAX = 128;
static const size_t KEY_NAME_MAX_CHARS = 32;
static const size_t KEY_NAME_MAX_BYTES = 64;

// 1 to 32 letters, digits, dots, dashes or underscores. Names are stored lowercase.
bool userNameValid(const String &name);
bool passwordValid(const String &password);

// 1 to 32 UTF-8 characters (at most 64 bytes), no control characters, no malformed sequences
bool apiKeyNameValid(const String &name);

static const size_t CATALOG_URL_MAX = 512;
bool catalogUrlNormalize(String &url);
