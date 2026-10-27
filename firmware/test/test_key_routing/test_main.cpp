#include <unity.h>
#include "auth/auth.h"
#include "core/action_log.h"
#include "http/action_runner.h"
#include "kvm/hid_keys.h"

static struct {
  template <typename... Args> void printf(const char *, Args...) {}
} Serial;

static bool mounted;
static unsigned sends;
static uint8_t sent[16];
static size_t sentCount;
static uint16_t sentHold, sentGap;

void keyboardSetup() {}
bool keyboardMounted() { return mounted; }
bool typeKeys(const uint8_t *keys, size_t count, uint16_t hold, uint16_t gap) {
  if (!mounted) return false;
  sends++;
  sentCount = count;
  memcpy(sent, keys, count);
  sentHold = hold;
  sentGap = gap;
  return true;
}

// Compile the request runner and driver against the fake keyboard in this suite only.
#include "../../src/kvm/driver.cpp"
#include "../../src/http/action_runner.cpp"

static const KvmGroup GROUPS[] = {{"ports", "Ports"}};
static const Action ACTIONS[] = {
  {"pc1", "Target PC 1", "ports", HID_LALT, {HID_2}, KVM_SCOPE(40)},
  {"target-only", "Target only", "ports", HID_LCTRL, {HID_1}, KVM_SCOPE(41)},
};
static const KvmProfile TARGET = {
  "key-target", "Key target", KvmControl::UsbHotkeys, {3, 20, 30}, GROUPS, 1, ACTIONS, 2,
};

void setUp() {
  kvmSelectProfile("tesmart-dks202-m24");
  kvmUnregisterProfile(TARGET.id);
  kvmRegisterProfile(&TARGET);
  mounted = true;
  sends = 0;
  sentCount = 0;
  logClear();
}
void tearDown() { kvmUnregisterProfile(TARGET.id); }

static Principal key(uint64_t scopes) {
  Principal who;
  who.authenticated = true;
  who.viaKey = true;
  who.kvm = TARGET.id;
  who.user = "Target remote";
  who.scopes = scopes;
  return who;
}

void test_key_uses_bound_actions_hotkeys_and_timing_without_switching() {
  uint32_t revision = kvmProfileRevision();
  const Action *action = nullptr;
  TEST_ASSERT_EQUAL(200, runRequestedAction("pc1", "test", millis(), key(KVM_SCOPE(40)), action));
  TEST_ASSERT_EQUAL_PTR(&ACTIONS[0], action);
  TEST_ASSERT_EQUAL_UINT(1, sends);
  const uint8_t expected[] = {HID_LALT, HID_LALT, HID_LALT, HID_2};
  TEST_ASSERT_EQUAL_UINT(sizeof(expected), sentCount);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, sent, sentCount);
  TEST_ASSERT_EQUAL_UINT16(20, sentHold);
  TEST_ASSERT_EQUAL_UINT16(30, sentGap);
  TEST_ASSERT_EQUAL_STRING("tesmart-dks202-m24", kvmProfile().id);
  TEST_ASSERT_EQUAL_UINT32(revision, kvmProfileRevision());
  LogEntry entry;
  TEST_ASSERT_TRUE(logGet(0, entry));
  TEST_ASSERT_EQUAL(LogWho::Key, entry.whoKind);
  TEST_ASSERT_EQUAL_STRING("Target remote", entry.who);
}

void test_scope_bits_are_checked_against_the_bound_profile() {
  const Action *action = nullptr;
  TEST_ASSERT_EQUAL(403, runRequestedAction("pc1", "test", millis(), key(KVM_SCOPE(0)), action));
  TEST_ASSERT_EQUAL_UINT(0, sends);
  TEST_ASSERT_EQUAL(403, runRequestedAction("target-only", "test", millis(), key(KVM_SCOPE(40)), action));
  TEST_ASSERT_EQUAL_UINT(0, sends);
}

void test_key_does_not_fall_back_to_selected_profile_actions() {
  const Action *action = nullptr;
  TEST_ASSERT_EQUAL(404, runRequestedAction("mon1", "test", millis(), key(scopeAll(TARGET)), action));
  TEST_ASSERT_NULL(action);
  TEST_ASSERT_EQUAL_UINT(0, sends);
}

void test_missing_bound_profile_does_not_fall_back_to_selected_profile() {
  kvmUnregisterProfile(TARGET.id);
  const Action *action = nullptr;
  TEST_ASSERT_EQUAL(404, runRequestedAction("pc1", "test", millis(), key(~0ull), action));
  TEST_ASSERT_NULL(action);
  TEST_ASSERT_EQUAL_UINT(0, sends);
}

void test_disconnected_keyboard_prevents_bound_key_action() {
  mounted = false;
  const Action *action = nullptr;
  TEST_ASSERT_EQUAL(503, runRequestedAction("pc1", "test", millis(), key(KVM_SCOPE(40)), action));
  TEST_ASSERT_EQUAL_UINT(0, sends);
}

void test_sessions_keep_using_the_selected_profile() {
  Principal who;
  who.authenticated = true;
  who.admin = true;
  who.user = "admin";
  const Action *action = nullptr;
  TEST_ASSERT_EQUAL(200, runRequestedAction("pc1", "test", millis(), who, action));
  TEST_ASSERT_EQUAL_PTR(findAction("pc1"), action);
  TEST_ASSERT_TRUE(action != &ACTIONS[0]);
  TEST_ASSERT_EQUAL_UINT(1, sends);
  TEST_ASSERT_EQUAL_UINT16(kvmProfile().hotkeys.holdMs, sentHold);
  TEST_ASSERT_EQUAL_UINT16(kvmProfile().hotkeys.gapMs, sentGap);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_key_uses_bound_actions_hotkeys_and_timing_without_switching);
  RUN_TEST(test_scope_bits_are_checked_against_the_bound_profile);
  RUN_TEST(test_key_does_not_fall_back_to_selected_profile_actions);
  RUN_TEST(test_missing_bound_profile_does_not_fall_back_to_selected_profile);
  RUN_TEST(test_disconnected_keyboard_prevents_bound_key_action);
  RUN_TEST(test_sessions_keep_using_the_selected_profile);
  return UNITY_END();
}
