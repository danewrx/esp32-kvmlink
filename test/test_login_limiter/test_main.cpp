#include <Arduino.h>
#include <unity.h>
#include "auth/login_limiter.h"

static const uint32_t A = 0x0a0a0a01;
static const uint32_t B = 0x0a0a0a02;
static uint32_t now = 0;

static void advance(uint32_t ms) {
  now += ms;
  testSetMillis(now);
}

// Each test starts two hours later, so everything the limiter remembers has expired.
void setUp() { advance(2UL * 60UL * 60UL * 1000UL); }
void tearDown() {}

static void fail(uint32_t ip, int times) {
  for (int i = 0; i < times; i++) loginFailed(ip);
}

void test_failures_below_the_limit_are_allowed() {
  fail(A, LOGIN_MAX_FAILURES - 1);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

void test_reaching_the_limit_locks_the_client() {
  fail(A, LOGIN_MAX_FAILURES);
  TEST_ASSERT_EQUAL_UINT32(LOGIN_LOCK_BASE_S, loginRetryAfter(A));
}

void test_the_wait_counts_down_and_ends() {
  fail(A, LOGIN_MAX_FAILURES);
  advance(10000);
  TEST_ASSERT_EQUAL_UINT32(LOGIN_LOCK_BASE_S - 10, loginRetryAfter(A));
  advance((LOGIN_LOCK_BASE_S - 10) * 1000UL);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

void test_the_wait_rounds_up_to_whole_seconds() {
  fail(A, LOGIN_MAX_FAILURES);
  advance(500);
  TEST_ASSERT_EQUAL_UINT32(LOGIN_LOCK_BASE_S, loginRetryAfter(A));
}

void test_repeat_lockouts_double_up_to_the_cap() {
  uint32_t expected = LOGIN_LOCK_BASE_S;
  for (int round = 0; round < 8; round++) {
    fail(A, LOGIN_MAX_FAILURES);
    TEST_ASSERT_EQUAL_UINT32(expected, loginRetryAfter(A));
    advance(expected * 1000UL + 1000);
    TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
    expected = expected * 2 > LOGIN_LOCK_MAX_S ? LOGIN_LOCK_MAX_S : expected * 2;
    advance(LOGIN_GLOBAL_WINDOW_S * 1000UL + 1000);
  }
}

void test_success_clears_the_failures() {
  fail(A, LOGIN_MAX_FAILURES - 1);
  loginSucceeded(A);
  fail(A, LOGIN_MAX_FAILURES - 1);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

void test_clients_are_tracked_separately() {
  fail(A, LOGIN_MAX_FAILURES);
  TEST_ASSERT_TRUE(loginRetryAfter(A) > 0);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(B));
}

void test_many_failures_across_clients_trip_the_global_limit() {
  for (int i = 0; i < LOGIN_GLOBAL_MAX; i++) loginFailed(0x0b000000 + i);
  TEST_ASSERT_TRUE(loginRetryAfter(B) > 0);
  TEST_ASSERT_TRUE(loginRetryAfter(B) <= LOGIN_GLOBAL_WINDOW_S);
  advance(LOGIN_GLOBAL_WINDOW_S * 1000UL + 1);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(B));
}

void test_old_global_failures_do_not_lock_out_a_long_running_board() {
  for (int i = 0; i < LOGIN_GLOBAL_MAX; i++) loginFailed(0x0d000000 + i);
  advance(30UL * 24UL * 60UL * 60UL * 1000UL);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
  advance(15UL * 24UL * 60UL * 60UL * 1000UL);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

void test_a_failed_attempt_after_weeks_of_uptime_does_not_lock_the_client() {
  advance(30UL * 24UL * 60UL * 60UL * 1000UL);
  fail(A, 1);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
  fail(A, LOGIN_MAX_FAILURES - 2);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

void test_a_client_is_forgotten_after_an_hour() {
  fail(A, LOGIN_MAX_FAILURES - 1);
  advance(61UL * 60UL * 1000UL);
  fail(A, LOGIN_MAX_FAILURES - 1);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

void test_a_full_table_still_tracks_new_clients() {
  for (uint32_t i = 0; i < 20; i++) {
    fail(0x0c000000 + i, LOGIN_MAX_FAILURES);
    advance(LOGIN_GLOBAL_WINDOW_S * 1000UL + 1000);
  }
  fail(A, LOGIN_MAX_FAILURES);
  TEST_ASSERT_TRUE(loginRetryAfter(A) > 0);
}

void test_millis_wraparound() {
  now = 0xFFFFFFFFu - 20000;
  testSetMillis(now);
  fail(A, LOGIN_MAX_FAILURES);
  TEST_ASSERT_EQUAL_UINT32(LOGIN_LOCK_BASE_S, loginRetryAfter(A));
  advance(40000);
  TEST_ASSERT_EQUAL_UINT32(LOGIN_LOCK_BASE_S - 40, loginRetryAfter(A));
  advance(30000);
  TEST_ASSERT_EQUAL_UINT32(0, loginRetryAfter(A));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_failures_below_the_limit_are_allowed);
  RUN_TEST(test_reaching_the_limit_locks_the_client);
  RUN_TEST(test_the_wait_counts_down_and_ends);
  RUN_TEST(test_the_wait_rounds_up_to_whole_seconds);
  RUN_TEST(test_repeat_lockouts_double_up_to_the_cap);
  RUN_TEST(test_success_clears_the_failures);
  RUN_TEST(test_clients_are_tracked_separately);
  RUN_TEST(test_many_failures_across_clients_trip_the_global_limit);
  RUN_TEST(test_old_global_failures_do_not_lock_out_a_long_running_board);
  RUN_TEST(test_a_failed_attempt_after_weeks_of_uptime_does_not_lock_the_client);
  RUN_TEST(test_a_client_is_forgotten_after_an_hour);
  RUN_TEST(test_a_full_table_still_tracks_new_clients);
  RUN_TEST(test_millis_wraparound);
  return UNITY_END();
}
