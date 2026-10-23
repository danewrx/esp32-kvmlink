#include <unity.h>
#include "auth/scopes.h"
#include "kvm/actions.h"

void setUp() {}
void tearDown() {}

static uint64_t bitOf(const char *id) {
  const Action *action = findAction(id);
  TEST_ASSERT_NOT_NULL_MESSAGE(action, id);
  return action->scope;
}

// Stored API keys depend on these values, so they must never change.
void test_tesmart_scope_bits_are_permanent() {
  static const char *ids[] = {"pc1", "pc2", "prev", "next", "mon1", "mon2", "focus", "follow", "usb-audio",
                              "km-mode", "network", "edid", "wheel", "buzzer", "rgb-off", "rgb-follow",
                              "rgb-marquee", "rgb-breath"};
  for (unsigned bit = 0; bit < sizeof(ids) / sizeof(ids[0]); bit++) {
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(1ull << bit, bitOf(ids[bit]), ids[bit]);
  }
  TEST_ASSERT_EQUAL_UINT64(1ull << 18, SCOPE_LOG_READ);
}

void test_groups_split_the_actions_without_overlap() {
  uint64_t seen = 0;
  for (size_t i = 0; i < scopeGroupCount(); i++) {
    uint64_t mask = scopeGroup(i).mask;
    TEST_ASSERT_TRUE(mask != 0);
    TEST_ASSERT_EQUAL_UINT64(0, seen & mask);
    seen |= mask;
  }
  TEST_ASSERT_EQUAL_UINT64(scopeActionsAll(), seen);
  TEST_ASSERT_EQUAL_UINT64(0, scopeActionsAll() & SCOPE_LOG_READ);
  TEST_ASSERT_EQUAL_UINT64(scopeActionsAll() | SCOPE_LOG_READ, scopeAll());
}

void test_every_action_has_a_name_that_parses_back() {
  for (size_t i = 0; i < actionCount(); i++) {
    const Action &a = actionAt(i);
    const char *name = scopeName(a.scope);
    TEST_ASSERT_TRUE_MESSAGE(name[0] != '\0', a.id);
    uint64_t mask = 0;
    String bad;
    TEST_ASSERT_TRUE(scopesFromNames(name, mask, bad));
    TEST_ASSERT_EQUAL_UINT64(a.scope, mask);
  }
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_EQUAL_STRING("log:read", scopeName(SCOPE_LOG_READ));
  TEST_ASSERT_TRUE(scopesFromNames("log:read", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(SCOPE_LOG_READ, mask);
}

void test_unknown_bit_has_no_name() {
  TEST_ASSERT_EQUAL_STRING("", scopeName(1ull << 30));
  TEST_ASSERT_EQUAL_STRING("", scopeName(1ull << 63));
}

void test_group_and_all_names_expand() {
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_TRUE(scopesFromNames("actions:switch-pc", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(bitOf("pc1") | bitOf("pc2") | bitOf("prev") | bitOf("next"), mask);
  TEST_ASSERT_TRUE(scopesFromNames("actions", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(scopeActionsAll(), mask);
}

void test_lists_combine_and_ignore_spaces() {
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_TRUE(scopesFromNames(" actions:pc1 , log:read ,actions:mon2", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(bitOf("pc1") | SCOPE_LOG_READ | bitOf("mon2"), mask);
  TEST_ASSERT_TRUE(scopesFromNames("actions:pc1,,", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(bitOf("pc1"), mask);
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
  appendScopeNamesJson(out, bitOf("pc1") | SCOPE_LOG_READ);
  TEST_ASSERT_EQUAL_STRING("\"actions:pc1\",\"log:read\"", out.c_str());
  String none;
  appendScopeNamesJson(none, 0);
  TEST_ASSERT_EQUAL_STRING("", none.c_str());
}

void test_masks_use_all_64_bits() {
  uint64_t mask = bitOf("pc1") | (1ull << 40);
  String out;
  appendScopeNamesJson(out, mask);
  TEST_ASSERT_EQUAL_STRING("\"actions:pc1\"", out.c_str());
  TEST_ASSERT_TRUE((mask & ~scopeAll()) != 0);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_tesmart_scope_bits_are_permanent);
  RUN_TEST(test_groups_split_the_actions_without_overlap);
  RUN_TEST(test_every_action_has_a_name_that_parses_back);
  RUN_TEST(test_unknown_bit_has_no_name);
  RUN_TEST(test_group_and_all_names_expand);
  RUN_TEST(test_lists_combine_and_ignore_spaces);
  RUN_TEST(test_unknown_scope_is_reported);
  RUN_TEST(test_empty_list_is_rejected_without_a_bad_name);
  RUN_TEST(test_names_are_case_sensitive);
  RUN_TEST(test_names_to_json);
  RUN_TEST(test_masks_use_all_64_bits);
  return UNITY_END();
}
