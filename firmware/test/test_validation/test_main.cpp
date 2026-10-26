#include <unity.h>
#include "core/validation.h"

void setUp() {}
void tearDown() {}

static String repeat(const char *unit, int times) {
  String out;
  for (int i = 0; i < times; i++) out += unit;
  return out;
}

void test_user_names() {
  TEST_ASSERT_TRUE(userNameValid("dane"));
  TEST_ASSERT_TRUE(userNameValid("Dane.B_2-x"));
  TEST_ASSERT_TRUE(userNameValid(repeat("a", 32)));
  TEST_ASSERT_FALSE(userNameValid(repeat("a", 33)));
  TEST_ASSERT_FALSE(userNameValid(""));
  TEST_ASSERT_FALSE(userNameValid("has space"));
  TEST_ASSERT_FALSE(userNameValid("semi;colon"));
  TEST_ASSERT_FALSE(userNameValid("<b>"));
  TEST_ASSERT_FALSE(userNameValid("caf\xc3\xa9"));
}

void test_password_length_limits() {
  TEST_ASSERT_FALSE(passwordValid(repeat("a", 7)));
  TEST_ASSERT_TRUE(passwordValid(repeat("a", 8)));
  TEST_ASSERT_TRUE(passwordValid(repeat("a", 128)));
  TEST_ASSERT_FALSE(passwordValid(repeat("a", 129)));
  TEST_ASSERT_FALSE(passwordValid(""));
}

void test_key_names_count_characters_not_bytes() {
  TEST_ASSERT_TRUE(apiKeyNameValid("rofi menu"));
  TEST_ASSERT_TRUE(apiKeyNameValid(repeat("a", 32)));
  TEST_ASSERT_FALSE(apiKeyNameValid(repeat("a", 33)));
  TEST_ASSERT_TRUE(apiKeyNameValid(repeat("\xd0\x96", 32)));   // 32 two-byte characters, 64 bytes
  TEST_ASSERT_FALSE(apiKeyNameValid(repeat("\xd0\x96", 33)));
  TEST_ASSERT_TRUE(apiKeyNameValid(repeat("\xf0\x9f\x98\x80", 16)));  // 4-byte characters
  TEST_ASSERT_FALSE(apiKeyNameValid(repeat("\xe2\x82\xac", 22)));  // 66 bytes
}

void test_key_names_reject_empty_and_control_characters() {
  TEST_ASSERT_FALSE(apiKeyNameValid(""));
  TEST_ASSERT_FALSE(apiKeyNameValid("a\nb"));
  TEST_ASSERT_FALSE(apiKeyNameValid("a\tb"));
  TEST_ASSERT_FALSE(apiKeyNameValid("a\x7f"));
}

void test_key_names_reject_malformed_utf8() {
  TEST_ASSERT_FALSE(apiKeyNameValid("\x80"));            // lone continuation byte
  TEST_ASSERT_FALSE(apiKeyNameValid("\xc0\x80"));        // overlong
  TEST_ASSERT_FALSE(apiKeyNameValid("\xc3"));            // truncated
  TEST_ASSERT_FALSE(apiKeyNameValid("ab\xe2\x82"));      // truncated three-byte sequence
  TEST_ASSERT_FALSE(apiKeyNameValid("\xc3\x28"));        // bad continuation
  TEST_ASSERT_FALSE(apiKeyNameValid("\xf5\x80\x80\x80"));  // beyond U+10FFFF
  TEST_ASSERT_FALSE(apiKeyNameValid("\xff"));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_user_names);
  RUN_TEST(test_password_length_limits);
  RUN_TEST(test_key_names_count_characters_not_bytes);
  RUN_TEST(test_key_names_reject_empty_and_control_characters);
  RUN_TEST(test_key_names_reject_malformed_utf8);
  return UNITY_END();
}
