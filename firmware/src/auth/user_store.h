#pragma once

#include <Arduino.h>
#include "core/validation.h"

enum class Role : uint8_t { Admin = 1, Operator = 2 };

static const size_t MAX_USERS = 8;
static constexpr char DEFAULT_USERNAME[] = "admin";

// Names are stored lowercase, so lookups are case-insensitive.

void userStoreLoad();

bool userCreate(const String &name, const String &password, Role role);
bool userVerify(const String &name, const String &password, Role *role = nullptr);
bool userSetPassword(const String &name, const String &password);

bool userDelete(const String &name);
bool userUpdate(const String &name, const String &newName, const String &newPassword);
bool userRole(const String &name, Role &role);
String defaultAdminName();
bool multiAccountEnabled();
bool setMultiAccountEnabled(bool enabled);

size_t userCount();
bool userNameAt(size_t index, String &name, Role *role = nullptr);

// Removes every user.
void userStoreReset();
