#pragma once

#include <Arduino.h>
#include "core/validation.h"

enum class Role : uint8_t { Admin = 1 };

static const size_t MAX_USERS = 8;

// Names are stored lowercase, so lookups are case-insensitive.

void userStoreLoad();

bool userCreate(const String &name, const String &password, Role role);
bool userVerify(const String &name, const String &password, Role *role = nullptr);
bool userSetPassword(const String &name, const String &password);

bool userDelete(const String &name);

size_t userCount();
bool userNameAt(size_t index, String &name);

// Removes every user.
void userStoreReset();
