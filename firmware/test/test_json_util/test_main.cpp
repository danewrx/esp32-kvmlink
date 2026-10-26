#include <unity.h>
#include "core/json_util.h"

void setUp() {}
void tearDown() {}

static String escaped(const char *text) {
  String out;
  appendJsonEscaped(out, text);
  return out;
}

void test_escapes_quotes_and_backslashes() {
  TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c", escaped("a\"b\\c").c_str());
}

void test_escapes_control_characters() {
  TEST_ASSERT_EQUAL_STRING("a\\u000ab\\u0009c\\u001f", escaped("a\nb\tc\x1f").c_str());
}

void test_utf8_passes_through() {
  TEST_ASSERT_EQUAL_STRING("caf\xc3\xa9 \xe2\x82\xac", escaped("caf\xc3\xa9 \xe2\x82\xac").c_str());
}

void test_appends_to_existing_text() {
  String out = "x";
  appendJsonEscaped(out, "y");
  TEST_ASSERT_EQUAL_STRING("xy", out.c_str());
}

void test_error_message_is_a_sentence() {
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"invalid username or password\",\"message\":\"Invalid username or password.\"}",
                           jsonError("invalid username or password").c_str());
}

void test_error_message_keeps_existing_punctuation() {
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"Done.\",\"message\":\"Done.\"}", jsonError("Done.").c_str());
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"why?\",\"message\":\"Why?\"}", jsonError("why?").c_str());
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"stop!\",\"message\":\"Stop!\"}", jsonError("stop!").c_str());
}

void test_explicit_message_is_used_as_is() {
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"forbidden\",\"message\":\"Your account is not allowed to do that\"}",
                           jsonError("forbidden", "Your account is not allowed to do that").c_str());
}

void test_error_text_is_escaped() {
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"bad \\\"x\\\"\",\"message\":\"Bad \\\"x\\\".\"}", jsonError("bad \"x\"").c_str());
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_escapes_quotes_and_backslashes);
  RUN_TEST(test_escapes_control_characters);
  RUN_TEST(test_utf8_passes_through);
  RUN_TEST(test_appends_to_existing_text);
  RUN_TEST(test_error_message_is_a_sentence);
  RUN_TEST(test_error_message_keeps_existing_punctuation);
  RUN_TEST(test_explicit_message_is_used_as_is);
  RUN_TEST(test_error_text_is_escaped);
  return UNITY_END();
}
