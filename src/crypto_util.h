#pragma once

#include <Arduino.h>

static const size_t SHA256_LEN = 32;

void randomBytes(uint8_t *out, size_t len);

String toHex(const uint8_t *data, size_t len);
bool fromHex(const char *hex, uint8_t *out, size_t len);

void sha256(const uint8_t *data, size_t len, uint8_t out[SHA256_LEN]);
bool pbkdf2Sha256(const char *password, size_t passwordLen, const uint8_t *salt, size_t saltLen,
                  uint32_t iterations, uint8_t *out, size_t outLen);

bool constantTimeEqual(const uint8_t *a, const uint8_t *b, size_t len);
