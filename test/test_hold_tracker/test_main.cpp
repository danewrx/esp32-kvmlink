#include <unity.h>
#include "device/hold_tracker.h"

void setUp() {}
void tearDown() {}

// Releases the button after `heldMs`, polling every 10 ms like the main loop, and returns the decision.
static RecoveryAction pressAndRelease(HoldTracker &t, uint32_t start, uint32_t heldMs) {
  RecoveryAction last = RecoveryAction::None;
  for (uint32_t elapsed = 0; elapsed < heldMs; elapsed += 10) last = t.update(true, start + elapsed);
  TEST_ASSERT_EQUAL(RecoveryAction::None, last);
  RecoveryAction action = RecoveryAction::None;
  for (uint32_t elapsed = heldMs; elapsed < heldMs + 100; elapsed += 10) {
    RecoveryAction a = t.update(false, start + elapsed);
    if (a != RecoveryAction::None) action = a;
  }
  return action;
}

void test_short_press_does_nothing() {
  HoldTracker t;
  t.update(false, 0);
  TEST_ASSERT_EQUAL(RecoveryAction::None, pressAndRelease(t, 1000, 500));
  TEST_ASSERT_EQUAL(RecoveryAction::None, pressAndRelease(t, 5000, RECOVERY_HOLD_ACCOUNTS_MS - 100));
}

void test_hold_resets_accounts_on_release() {
  HoldTracker t;
  t.update(false, 0);
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAccounts, pressAndRelease(t, 1000, RECOVERY_HOLD_ACCOUNTS_MS + 100));
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAccounts, pressAndRelease(t, 20000, RECOVERY_HOLD_ALL_MS - 200));
}

void test_long_hold_resets_everything_on_release() {
  HoldTracker t;
  t.update(false, 0);
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAll, pressAndRelease(t, 1000, RECOVERY_HOLD_ALL_MS + 100));
}

void test_stages_while_held() {
  HoldTracker t;
  t.update(false, 0);
  uint32_t start = 1000;
  for (uint32_t now = start; now <= start + RECOVERY_HOLD_ALL_MS + 100; now += 10) {
    t.update(true, now);
    uint32_t held = now - start;
    if (held > 100 && held < RECOVERY_HOLD_ACCOUNTS_MS - 100) TEST_ASSERT_EQUAL_UINT8(0, t.stage(now));
    if (held > RECOVERY_HOLD_ACCOUNTS_MS + 100 && held < RECOVERY_HOLD_ALL_MS - 100) TEST_ASSERT_EQUAL_UINT8(1, t.stage(now));
    if (held > RECOVERY_HOLD_ALL_MS + 50) TEST_ASSERT_EQUAL_UINT8(2, t.stage(now));
  }
}

void test_button_held_at_boot_is_ignored() {
  HoldTracker t;
  t.update(true, 0);
  for (uint32_t now = 10; now < RECOVERY_HOLD_ALL_MS + 2000; now += 10) {
    t.update(true, now);
    TEST_ASSERT_EQUAL_UINT8(0, t.stage(now));
  }
  TEST_ASSERT_EQUAL(RecoveryAction::None, t.update(false, RECOVERY_HOLD_ALL_MS + 2010));
  TEST_ASSERT_EQUAL(RecoveryAction::None, t.update(false, RECOVERY_HOLD_ALL_MS + 2100));
  // the next real hold works
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAccounts, pressAndRelease(t, 30000, RECOVERY_HOLD_ACCOUNTS_MS + 100));
}

void test_contact_bounce_does_not_restart_the_hold() {
  HoldTracker t;
  t.update(false, 0);
  uint32_t now = 1000;
  for (; now < 1000 + RECOVERY_HOLD_ACCOUNTS_MS + 200; now += 10) {
    bool bounce = now % 1000 == 0 && now > 1000;
    t.update(!bounce, now);
  }
  RecoveryAction action = RecoveryAction::None;
  for (uint32_t end = now + 100; now < end; now += 10) {
    RecoveryAction a = t.update(false, now);
    if (a != RecoveryAction::None) action = a;
  }
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAccounts, action);
}

void test_millis_wraparound() {
  HoldTracker t;
  uint32_t start = 0xFFFFFFFFu - 1500;
  t.update(false, start - 100);
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAccounts, pressAndRelease(t, start, RECOVERY_HOLD_ACCOUNTS_MS + 100));
}

void test_repeated_presses() {
  HoldTracker t;
  t.update(false, 0);
  uint32_t now = 1000;
  for (int i = 0; i < 3; i++) {
    TEST_ASSERT_EQUAL(RecoveryAction::None, pressAndRelease(t, now, 300));
    now += 1000;
  }
  TEST_ASSERT_EQUAL(RecoveryAction::ResetAccounts, pressAndRelease(t, now, RECOVERY_HOLD_ACCOUNTS_MS + 100));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_short_press_does_nothing);
  RUN_TEST(test_hold_resets_accounts_on_release);
  RUN_TEST(test_long_hold_resets_everything_on_release);
  RUN_TEST(test_stages_while_held);
  RUN_TEST(test_button_held_at_boot_is_ignored);
  RUN_TEST(test_contact_bounce_does_not_restart_the_hold);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_repeated_presses);
  return UNITY_END();
}
