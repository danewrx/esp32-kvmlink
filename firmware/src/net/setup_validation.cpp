#include "net/setup_validation.h"

#include "core/validation.h"

const char *setupWifiError(const String &ssid, const String &password) {
  if (!ssid.length() || ssid.length() > 32) return "Choose a network, or type its name (up to 32 characters).";
  if (password.length() > 63) return "The password is too long (up to 63 characters).";
  if (password.length() && password.length() < 8) return "A Wi-Fi password is at least 8 characters.";
  return nullptr;
}

const char *setupAccountError(const String &username, const String &password, const String &confirm) {
  if (!userNameValid(username)) return "The username must be 1 to 32 letters, numbers, dots, dashes or underscores.";
  if (!passwordValid(password)) return "The account password must be 8 to 128 characters.";
  if (password != confirm) return "The two account passwords do not match.";
  if (password.equalsIgnoreCase(username)) return "The account password must not be the same as the username.";
  return nullptr;
}
