#include <unity.h>
#include "core/action_log.h"

void setUp() { logClear(); }
void tearDown() {}

void test_starts_empty() {
  LogEntry e;
  TEST_ASSERT_EQUAL_UINT32(0, logCount());
  TEST_ASSERT_FALSE(logGet(0, e));
}

void test_newest_entry_comes_first() {
  logAdd("1.1.1.1", "pc1", 200, 5, "dane", LogWho::User);
  logAdd("1.1.1.1", "pc2", 200, 6, "dane", LogWho::User);
  LogEntry e;
  TEST_ASSERT_TRUE(logGet(0, e));
  TEST_ASSERT_EQUAL_STRING("pc2", e.action);
  TEST_ASSERT_EQUAL_UINT32(2, e.seq);
  TEST_ASSERT_TRUE(logGet(1, e));
  TEST_ASSERT_EQUAL_STRING("pc1", e.action);
  TEST_ASSERT_EQUAL_STRING("dane", e.who);
  TEST_ASSERT_TRUE(e.whoKind == LogWho::User);
  TEST_ASSERT_FALSE(logGet(2, e));
}

void test_identical_failures_are_merged() {
  for (int i = 0; i < 5; i++) logAdd("1.1.1.1", "login", 401, 10, "dane", LogWho::Attempt);
  TEST_ASSERT_EQUAL_UINT32(1, logCount());
  LogEntry e;
  logGet(0, e);
  TEST_ASSERT_EQUAL_UINT16(5, e.count);
}

void test_successes_are_never_merged() {
  logAdd("1.1.1.1", "pc1", 200, 5, "dane", LogWho::User);
  logAdd("1.1.1.1", "pc1", 200, 5, "dane", LogWho::User);
  TEST_ASSERT_EQUAL_UINT32(2, logCount());
}

void test_failures_with_a_different_detail_stay_separate() {
  logAdd("1.1.1.1", "login", 401, 5, "dane", LogWho::Attempt);
  logAdd("1.1.1.2", "login", 401, 5, "dane", LogWho::Attempt);   // other client
  logAdd("1.1.1.2", "login", 401, 5, "bob", LogWho::Attempt);    // other name
  logAdd("1.1.1.2", "login", 401, 5, "bob", LogWho::Key);        // other kind of who
  logAdd("1.1.1.2", "login", 403, 5, "bob", LogWho::Key);        // other status
  logAdd("1.1.1.2", "pc1", 403, 5, "bob", LogWho::Key);          // other action
  TEST_ASSERT_EQUAL_UINT32(6, logCount());
}

void test_only_the_latest_entry_can_be_merged_into() {
  logAdd("1.1.1.1", "login", 401, 5);
  logAdd("1.1.1.1", "pc1", 200, 5, "dane", LogWho::User);
  logAdd("1.1.1.1", "login", 401, 5);
  TEST_ASSERT_EQUAL_UINT32(3, logCount());
}

void test_the_oldest_entries_are_dropped_when_full() {
  for (int i = 0; i < 150; i++) logAdd("1.1.1.1", "pc1", 200, 1);
  TEST_ASSERT_EQUAL_UINT32(LOG_CAPACITY, logCount());
  LogEntry e;
  logGet(0, e);
  TEST_ASSERT_EQUAL_UINT32(150, e.seq);
  logGet(LOG_CAPACITY - 1, e);
  TEST_ASSERT_EQUAL_UINT32(150 - LOG_CAPACITY + 1, e.seq);
  TEST_ASSERT_FALSE(logGet(LOG_CAPACITY, e));
}

void test_last_success_finds_the_latest_ok_run() {
  logAdd("1.1.1.1", "pc1", 200, 1);
  logAdd("1.1.1.1", "pc2", 200, 1);
  logAdd("1.1.1.1", "pc1", 503, 1);
  logAdd("1.1.1.1", "pc1", 200, 1);
  LogEntry e;
  TEST_ASSERT_TRUE(logLastSuccess("pc1", e));
  TEST_ASSERT_EQUAL_UINT32(4, e.seq);
  TEST_ASSERT_TRUE(logLastSuccess("pc2", e));
  TEST_ASSERT_EQUAL_UINT32(2, e.seq);
  TEST_ASSERT_FALSE(logLastSuccess("mon1", e));
}

void test_failures_do_not_count_as_a_last_success() {
  logAdd("1.1.1.1", "pc1", 503, 1);
  LogEntry e;
  TEST_ASSERT_FALSE(logLastSuccess("pc1", e));
}

void test_long_text_is_cut_not_overflowed() {
  const char *longName = "abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz0123456789abcdefgh";
  logAdd("255.255.255.255.255.255", "an-action-name-that-is-far-too-long-to-fit", 200, 1, longName, LogWho::Key);
  LogEntry e;
  logGet(0, e);
  TEST_ASSERT_EQUAL_UINT32(sizeof(e.client) - 1, strlen(e.client));
  TEST_ASSERT_EQUAL_UINT32(sizeof(e.action) - 1, strlen(e.action));
  TEST_ASSERT_EQUAL_UINT32(sizeof(e.who) - 1, strlen(e.who));
}

void test_duration_is_clamped() {
  logAdd("1.1.1.1", "pc1", 200, 1000000);
  LogEntry e;
  logGet(0, e);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, e.durationMs);
}

void test_clear_empties_the_log() {
  logAdd("1.1.1.1", "pc1", 200, 1);
  logClear();
  TEST_ASSERT_EQUAL_UINT32(0, logCount());
  logAdd("1.1.1.1", "pc2", 200, 1);
  LogEntry e;
  logGet(0, e);
  TEST_ASSERT_EQUAL_UINT32(1, e.seq);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_empty);
  RUN_TEST(test_newest_entry_comes_first);
  RUN_TEST(test_identical_failures_are_merged);
  RUN_TEST(test_successes_are_never_merged);
  RUN_TEST(test_failures_with_a_different_detail_stay_separate);
  RUN_TEST(test_only_the_latest_entry_can_be_merged_into);
  RUN_TEST(test_the_oldest_entries_are_dropped_when_full);
  RUN_TEST(test_last_success_finds_the_latest_ok_run);
  RUN_TEST(test_failures_do_not_count_as_a_last_success);
  RUN_TEST(test_long_text_is_cut_not_overflowed);
  RUN_TEST(test_duration_is_clamped);
  RUN_TEST(test_clear_empties_the_log);
  return UNITY_END();
}
