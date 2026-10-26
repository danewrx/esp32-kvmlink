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

void test_catalogue_urls_are_normalized() {
  const char *inputs[] = {"https://example.com/catalog", " https://example.com/catalog/index.json \n", "http://192.168.1.10:8081", "http://localhost:8081/index.json", "https://example.com/my%20catalog/"};
  const char *expected[] = {"https://example.com/catalog/", "https://example.com/catalog/", "http://192.168.1.10:8081/", "http://localhost:8081/", "https://example.com/my%20catalog/"};
  for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); i++) {
    String url = inputs[i];
    TEST_ASSERT_TRUE_MESSAGE(catalogUrlNormalize(url), inputs[i]);
    TEST_ASSERT_EQUAL_STRING(expected[i], url.c_str());
  }
}

void test_catalogue_urls_reject_invalid_endpoints() {
  for (const char *input : {"", "example.com/catalog", "ftp://example.com/", "https:///catalog/", "https://user:pass@example.com/", "https://example.com/?token=x", "https://example.com/#fragment", "https://example.com/a b/", "https://example.com/a\nb/", "http://example.com:0/", "http://example.com:65536/", "http://example.com:/", "http://example.com:80x/", "http://-invalid.com/", "http://example..com/", "https://example.com/../catalog/", "https://example.com/./catalog/", "https://example.com/%ZZ/", "https://example.com/\"/", "https://example.com/\\/"}) {
    String url = input;
    TEST_ASSERT_FALSE_MESSAGE(catalogUrlNormalize(url), input);
  }
  String maximum = String("https://example.com/") + repeat("a", 491) + "/";
  TEST_ASSERT_TRUE(catalogUrlNormalize(maximum));
  String tooLong = maximum + "a";
  TEST_ASSERT_FALSE(catalogUrlNormalize(tooLong));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_user_names);
  RUN_TEST(test_password_length_limits);
  RUN_TEST(test_key_names_count_characters_not_bytes);
  RUN_TEST(test_key_names_reject_empty_and_control_characters);
  RUN_TEST(test_key_names_reject_malformed_utf8);
  RUN_TEST(test_catalogue_urls_are_normalized);
  RUN_TEST(test_catalogue_urls_reject_invalid_endpoints);
  return UNITY_END();
}
