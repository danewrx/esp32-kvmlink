#include <unity.h>
#include <string>
#include "net/setup_validation.h"

void setUp() {}
void tearDown() {}

void test_wifi_accepts_open_and_protected_networks() {
  TEST_ASSERT_NULL(setupWifiError("Home network", "password123"));
  TEST_ASSERT_NULL(setupWifiError("Open network", ""));
  TEST_ASSERT_NULL(setupWifiError("  network with spaces  ", "password123"));
}

void test_wifi_requires_a_network_and_limits_ssid_bytes() {
  TEST_ASSERT_NOT_NULL(setupWifiError("", "password123"));
  TEST_ASSERT_NULL(setupWifiError(String(std::string(32, 'a')), "password123"));
  TEST_ASSERT_NOT_NULL(setupWifiError(String(std::string(33, 'a')), "password123"));
  TEST_ASSERT_NOT_NULL(setupWifiError("ééééééééééééééééé", "password123"));
}

void test_wifi_password_bounds_match_save_validation() {
  TEST_ASSERT_NOT_NULL(setupWifiError("Home", "short"));
  TEST_ASSERT_NULL(setupWifiError("Home", String(std::string(8, 'a'))));
  TEST_ASSERT_NULL(setupWifiError("Home", String(std::string(63, 'a'))));
  TEST_ASSERT_NOT_NULL(setupWifiError("Home", String(std::string(64, 'a'))));
}

void test_account_accepts_supported_username_characters() {
  TEST_ASSERT_NULL(setupAccountError("My.user-01_admin", "password123", "password123"));
}

void test_account_rejects_invalid_username_before_password_errors() {
  TEST_ASSERT_EQUAL_STRING("The username must be 1 to 32 letters, numbers, dots, dashes or underscores.",
                          setupAccountError("bad user", "x", "y"));
  TEST_ASSERT_NOT_NULL(setupAccountError("", "password123", "password123"));
  TEST_ASSERT_NOT_NULL(setupAccountError("é", "password123", "password123"));
}

void test_account_password_length_is_checked() {
  TEST_ASSERT_NOT_NULL(setupAccountError("admin", "short", "short"));
  String longest(std::string(128, 'a'));
  TEST_ASSERT_NULL(setupAccountError("admin", longest, longest));
  String tooLong(std::string(129, 'a'));
  TEST_ASSERT_NOT_NULL(setupAccountError("admin", tooLong, tooLong));
}

void test_account_requires_matching_passwords() {
  TEST_ASSERT_EQUAL_STRING("The two account passwords do not match.",
                          setupAccountError("admin", "password123", "different123"));
}

void test_account_password_cannot_equal_username_ignoring_case() {
  TEST_ASSERT_EQUAL_STRING("The account password must not be the same as the username.",
                          setupAccountError("LongUsername", "longusername", "longusername"));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_wifi_accepts_open_and_protected_networks);
  RUN_TEST(test_wifi_requires_a_network_and_limits_ssid_bytes);
  RUN_TEST(test_wifi_password_bounds_match_save_validation);
  RUN_TEST(test_account_accepts_supported_username_characters);
  RUN_TEST(test_account_rejects_invalid_username_before_password_errors);
  RUN_TEST(test_account_password_length_is_checked);
  RUN_TEST(test_account_requires_matching_passwords);
  RUN_TEST(test_account_password_cannot_equal_username_ignoring_case);
  return UNITY_END();
}
