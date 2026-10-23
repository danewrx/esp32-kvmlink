#include <unity.h>
#include "auth/scopes.h"

void setUp() {}
void tearDown() {}

// Stored API keys depend on these values, so they must never change.
void test_scope_bits_are_permanent() {
  TEST_ASSERT_EQUAL_UINT64(1ull << 0, SCOPE_PC1);
  TEST_ASSERT_EQUAL_UINT64(1ull << 3, SCOPE_NEXT);
  TEST_ASSERT_EQUAL_UINT64(1ull << 9, SCOPE_KM_MODE);
  TEST_ASSERT_EQUAL_UINT64(1ull << 13, SCOPE_BUZZER);
  TEST_ASSERT_EQUAL_UINT64(1ull << 17, SCOPE_RGB_BREATH);
  TEST_ASSERT_EQUAL_UINT64(1ull << 18, SCOPE_LOG_READ);
}

void test_groups_split_the_actions_without_overlap() {
  uint64_t seen = 0;
  for (size_t i = 0; i < scopeGroupCount(); i++) {
    uint64_t mask = scopeGroup(i).mask;
    TEST_ASSERT_EQUAL_UINT64(0, seen & mask);
    seen |= mask;
  }
  TEST_ASSERT_EQUAL_UINT64(SCOPES_ACTIONS_ALL, seen);
  TEST_ASSERT_EQUAL_UINT64(0, SCOPES_ACTIONS_ALL & SCOPE_LOG_READ);
}

void test_every_bit_has_a_name_that_parses_back() {
  for (uint64_t bit = 1; bit <= SCOPE_LOG_READ; bit <<= 1) {
    const char *name = scopeName(bit);
    TEST_ASSERT_TRUE_MESSAGE(name[0] != '\0', "scope bit without a name");
    uint64_t mask = 0;
    String bad;
    TEST_ASSERT_TRUE(scopesFromNames(name, mask, bad));
    TEST_ASSERT_EQUAL_UINT64(bit, mask);
  }
}

void test_unknown_bit_has_no_name() {
  TEST_ASSERT_EQUAL_STRING("", scopeName(1ull << 30));
  TEST_ASSERT_EQUAL_STRING("", scopeName(1ull << 63));
}

void test_masks_use_all_64_bits() {
  uint64_t mask = SCOPE_PC1 | (1ull << 40);
  String out;
  appendScopeNamesJson(out, mask);
  TEST_ASSERT_EQUAL_STRING("\"actions:pc1\"", out.c_str());
  TEST_ASSERT_EQUAL_UINT64(0, SCOPE_ALL >> 19);
  TEST_ASSERT_TRUE((mask & ~SCOPE_ALL) != 0);
}

void test_action_ids_map_to_scopes() {
  Action pc1 = {"pc1", "Select PC 1", "Switch PC", 0, {0, 0}, nullptr};
  Action unknown = {"nope", "?", "?", 0, {0, 0}, nullptr};
  TEST_ASSERT_EQUAL_UINT64(SCOPE_PC1, scopeForAction(pc1));
  TEST_ASSERT_EQUAL_UINT64(0, scopeForAction(unknown));
}

void test_group_and_all_names_expand() {
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_TRUE(scopesFromNames("actions:switch-pc", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(SCOPES_SWITCH_PC, mask);
  TEST_ASSERT_TRUE(scopesFromNames("actions", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(SCOPES_ACTIONS_ALL, mask);
}

void test_lists_combine_and_ignore_spaces() {
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_TRUE(scopesFromNames(" actions:pc1 , log:read ,actions:mon2", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(SCOPE_PC1 | SCOPE_LOG_READ | SCOPE_MON2, mask);
  TEST_ASSERT_TRUE(scopesFromNames("actions:pc1,,", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(SCOPE_PC1, mask);
}

void test_unknown_scope_is_reported() {
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_FALSE(scopesFromNames("actions:pc1,admin", mask, bad));
  TEST_ASSERT_EQUAL_STRING("admin", bad.c_str());
}

void test_empty_list_is_rejected_without_a_bad_name() {
  uint64_t mask = 99;
  String bad;
  TEST_ASSERT_FALSE(scopesFromNames("", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(0, mask);
  TEST_ASSERT_EQUAL_STRING("", bad.c_str());
  TEST_ASSERT_FALSE(scopesFromNames(" , ", mask, bad));
}

void test_names_are_case_sensitive() {
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_FALSE(scopesFromNames("Actions", mask, bad));
  TEST_ASSERT_FALSE(scopesFromNames("LOG:READ", mask, bad));
}

void test_names_to_json() {
  String out;
  appendScopeNamesJson(out, SCOPE_PC1 | SCOPE_LOG_READ);
  TEST_ASSERT_EQUAL_STRING("\"actions:pc1\",\"log:read\"", out.c_str());
  String none;
  appendScopeNamesJson(none, 0);
  TEST_ASSERT_EQUAL_STRING("", none.c_str());
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_scope_bits_are_permanent);
  RUN_TEST(test_groups_split_the_actions_without_overlap);
  RUN_TEST(test_every_bit_has_a_name_that_parses_back);
  RUN_TEST(test_unknown_bit_has_no_name);
  RUN_TEST(test_masks_use_all_64_bits);
  RUN_TEST(test_action_ids_map_to_scopes);
  RUN_TEST(test_group_and_all_names_expand);
  RUN_TEST(test_lists_combine_and_ignore_spaces);
  RUN_TEST(test_unknown_scope_is_reported);
  RUN_TEST(test_empty_list_is_rejected_without_a_bad_name);
  RUN_TEST(test_names_are_case_sensitive);
  RUN_TEST(test_names_to_json);
  return UNITY_END();
}
