#include <initializer_list>
#include <string.h>
#include <unity.h>
#include "kvm/actions.h"
#include "kvm/hid_keys.h"
#include "kvm/hotkey.h"
#include "kvm/profiles.h"
#include "kvm/manifest.h"
#include <fstream>
#include <iterator>
#include <string>

static KvmManifest downloaded;
void setUp() {
  if (kvmProfileById("tesmart-dks203-m24")) return;
  std::ifstream file(KVM_TEST_CATALOG_DIR "/brands/tesmart/models/dks203-m24/manifest.json");
  std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  const char *error = nullptr;
  TEST_ASSERT_TRUE_MESSAGE(downloaded.parse(json.c_str(), json.size(), error), error ? error : "Could not load catalogue profile");
  TEST_ASSERT_TRUE(kvmRegisterProfile(&downloaded.profile()));
}
void tearDown() {}

static bool validId(const char *id, size_t maxLen) {
  size_t length = strlen(id);
  if (!length || length > maxLen) return false;
  for (size_t i = 0; i < length; i++) {
    char c = id[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

static int bitIndex(uint64_t scope) {
  return scope && !(scope & (scope - 1)) ? __builtin_ctzll(scope) : -1;
}

// These rules hold for every KVM that is added, so a new profile is checked as soon as it is registered.
void test_every_profile_is_well_formed() {
  TEST_ASSERT_TRUE(kvmProfileCount() >= 1);
  for (size_t p = 0; p < kvmProfileCount(); p++) {
    const KvmProfile &profile = kvmProfileAt(p);
    TEST_ASSERT_TRUE_MESSAGE(validId(profile.id, KVM_ID_MAX), profile.id);
    TEST_ASSERT_TRUE(strlen(profile.name) > 0);
    TEST_ASSERT_TRUE(profile.hotkeys.prefixTaps >= 1 && profile.hotkeys.prefixTaps <= 8);
    TEST_ASSERT_TRUE(profile.hotkeys.holdMs > 0 && profile.hotkeys.gapMs > 0);
    TEST_ASSERT_TRUE(profile.groupCount >= 1 && profile.groupCount <= KVM_MAX_GROUPS);
    TEST_ASSERT_TRUE(profile.actionCount >= 1 && profile.actionCount <= KVM_MAX_ACTIONS);

    for (size_t g = 0; g < profile.groupCount; g++) {
      TEST_ASSERT_TRUE_MESSAGE(validId(profile.groups[g].id, 24), profile.groups[g].id);
      TEST_ASSERT_TRUE(strlen(profile.groups[g].label) > 0);
    }

    uint64_t usedScopes = 0;
    for (size_t i = 0; i < profile.actionCount; i++) {
      const Action &a = profile.actions[i];
      TEST_ASSERT_TRUE_MESSAGE(validId(a.id, 24), a.id);
      TEST_ASSERT_TRUE_MESSAGE(strlen(a.label) > 0, a.id);
      TEST_ASSERT_TRUE_MESSAGE(a.prefix != 0, a.id);
      TEST_ASSERT_TRUE_MESSAGE(bitIndex(a.scope) >= 0, a.id);   // exactly one bit
      TEST_ASSERT_TRUE_MESSAGE(bitIndex(a.scope) != 18, a.id);  // reserved for reading the log
      TEST_ASSERT_EQUAL_UINT64_MESSAGE(0, usedScopes & a.scope, a.id);
      usedScopes |= a.scope;

      bool groupFound = false;
      for (size_t g = 0; g < profile.groupCount; g++) groupFound |= strcmp(a.group, profile.groups[g].id) == 0;
      TEST_ASSERT_TRUE_MESSAGE(groupFound, a.id);
    }
  }
}

// An action id and a group id become scope names ("actions:<id>"), so no two may match
void test_ids_are_unique_within_a_profile() {
  for (size_t p = 0; p < kvmProfileCount(); p++) {
    const KvmProfile &profile = kvmProfileAt(p);
    for (size_t i = 0; i < profile.actionCount; i++) {
      for (size_t j = i + 1; j < profile.actionCount; j++) {
        TEST_ASSERT_TRUE_MESSAGE(strcmp(profile.actions[i].id, profile.actions[j].id) != 0, profile.actions[i].id);
      }
      for (size_t g = 0; g < profile.groupCount; g++) {
        TEST_ASSERT_TRUE_MESSAGE(strcmp(profile.actions[i].id, profile.groups[g].id) != 0, profile.actions[i].id);
      }
    }
    for (size_t g = 0; g < profile.groupCount; g++) {
      for (size_t h = g + 1; h < profile.groupCount; h++) {
        TEST_ASSERT_TRUE_MESSAGE(strcmp(profile.groups[g].id, profile.groups[h].id) != 0, profile.groups[g].id);
      }
    }
  }
}

void test_profile_ids_are_unique() {
  for (size_t p = 0; p < kvmProfileCount(); p++) {
    for (size_t q = p + 1; q < kvmProfileCount(); q++) {
      TEST_ASSERT_TRUE(strcmp(kvmProfileAt(p).id, kvmProfileAt(q).id) != 0);
    }
  }
}

void test_profiles_are_found_by_id() {
  TEST_ASSERT_NOT_NULL(kvmProfileById("tesmart-dks202-m24"));
  TEST_ASSERT_NULL(kvmProfileById("nope"));
  TEST_ASSERT_FALSE(kvmSelectProfile("nope"));
  TEST_ASSERT_TRUE(kvmSelectProfile("tesmart-dks202-m24"));
  TEST_ASSERT_EQUAL_STRING("tesmart-dks202-m24", kvmProfile().id);
}

void test_tesmart_profile_matches_the_manual() {
  const KvmProfile &p = *kvmProfileById("tesmart-dks202-m24");
  TEST_ASSERT_EQUAL_STRING("TESmart DKS202-M24", p.name);
  TEST_ASSERT_EQUAL_UINT32(18, p.actionCount);
  TEST_ASSERT_EQUAL_UINT32(5, p.groupCount);
  TEST_ASSERT_EQUAL_UINT8(2, p.hotkeys.prefixTaps);
  TEST_ASSERT_EQUAL_UINT16(50, p.hotkeys.holdMs);
  TEST_ASSERT_EQUAL_UINT16(80, p.hotkeys.gapMs);
  TEST_ASSERT_EQUAL_STRING("Switch PC", kvmGroupLabel(p, "switch-pc"));
  TEST_ASSERT_EQUAL_STRING("KVM settings", kvmGroupLabel(p, "settings"));
  TEST_ASSERT_EQUAL_STRING("unknown", kvmGroupLabel(p, "unknown"));
}

void test_only_risky_actions_ask_for_confirmation() {
  int asking = 0;
  for (size_t i = 0; i < actionCount(); i++) {
    if (actionAt(i).confirm) asking++;
  }
  TEST_ASSERT_EQUAL(3, asking);
  TEST_ASSERT_NOT_NULL(findAction("km-mode")->confirm);
  TEST_ASSERT_NULL(findAction("pc1")->confirm);
}

static void expectSequenceFor(const char *profileId, const char *id, std::initializer_list<uint8_t> expected) {
  uint8_t out[16];
  const KvmProfile &profile = *kvmProfileById(profileId);
  kvmSelectProfile(profileId);
  size_t count = kvmHotkeySequence(profile, *findAction(id), out, sizeof(out));
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(expected.size(), count, id);
  size_t i = 0;
  for (uint8_t usage : expected) TEST_ASSERT_EQUAL_UINT8_MESSAGE(usage, out[i++], id);
  kvmSelectProfile("tesmart-dks202-m24");
}

static void expectSequence(const char *id, std::initializer_list<uint8_t> expected) {
  expectSequenceFor("tesmart-dks202-m24", id, expected);
}

// The keys typed to the KVM must stay exactly as the manual describes
void test_tesmart_hotkey_sequences() {
  expectSequence("pc1", {HID_RCTRL, HID_RCTRL, HID_1});
  expectSequence("pc2", {HID_RCTRL, HID_RCTRL, HID_2});
  expectSequence("prev", {HID_RCTRL, HID_RCTRL, HID_PGUP});
  expectSequence("focus", {HID_RALT, HID_RALT});
  expectSequence("follow", {HID_RCTRL, HID_RCTRL, HID_TILDE});
  expectSequence("km-mode", {HID_RCTRL, HID_RCTRL, HID_F2});
  expectSequence("buzzer", {HID_RCTRL, HID_RCTRL, HID_F11});
  expectSequence("rgb-off", {HID_RCTRL, HID_RCTRL, HID_L, HID_0});
  expectSequence("rgb-breath", {HID_RCTRL, HID_RCTRL, HID_L, HID_3});
}

void test_dks203_monitor_hotkeys() {
  expectSequenceFor("tesmart-dks203-m24", "mon1", {HID_RCTRL, HID_RCTRL, HID_LEFT});
  expectSequenceFor("tesmart-dks203-m24", "mon2", {HID_RCTRL, HID_RCTRL, HID_DOWN});
  expectSequenceFor("tesmart-dks203-m24", "mon3", {HID_RCTRL, HID_RCTRL, HID_RIGHT});
  expectSequenceFor("tesmart-dks203-m24", "focus", {HID_RALT, HID_RALT});
}

void test_dks203_has_one_more_action_than_the_dks202() {
  const KvmProfile &a = *kvmProfileById("tesmart-dks202-m24");
  const KvmProfile &b = *kvmProfileById("tesmart-dks203-m24");
  TEST_ASSERT_EQUAL_STRING("TESmart DKS203-M24", b.name);
  TEST_ASSERT_EQUAL_UINT32(a.actionCount + 1, b.actionCount);
  TEST_ASSERT_EQUAL_UINT32(a.groupCount, b.groupCount);
  TEST_ASSERT_EQUAL_UINT8(a.hotkeys.prefixTaps, b.hotkeys.prefixTaps);
  TEST_ASSERT_EQUAL_UINT16(a.hotkeys.holdMs, b.hotkeys.holdMs);
  TEST_ASSERT_EQUAL_UINT16(a.hotkeys.gapMs, b.hotkeys.gapMs);
}

// Every DKS202 action is on the DKS203 with the same id and scope bit, except the monitor 2 key
void test_dks203_shares_the_dks202_ids_and_scope_bits() {
  const KvmProfile &a = *kvmProfileById("tesmart-dks202-m24");
  const KvmProfile &b = *kvmProfileById("tesmart-dks203-m24");
  for (size_t i = 0; i < a.actionCount; i++) {
    const Action *match = nullptr;
    for (size_t j = 0; j < b.actionCount; j++) {
      if (strcmp(a.actions[i].id, b.actions[j].id) == 0) match = &b.actions[j];
    }
    TEST_ASSERT_NOT_NULL_MESSAGE(match, a.actions[i].id);
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(a.actions[i].scope, match->scope, a.actions[i].id);
    TEST_ASSERT_EQUAL_STRING(a.actions[i].group, match->group);
  }
}

void test_dks203_monitor_3_has_its_own_bit_past_the_log_scope() {
  const Action *mon3 = nullptr;
  const KvmProfile &b = *kvmProfileById("tesmart-dks203-m24");
  for (size_t i = 0; i < b.actionCount; i++) {
    if (strcmp(b.actions[i].id, "mon3") == 0) mon3 = &b.actions[i];
  }
  TEST_ASSERT_NOT_NULL(mon3);
  TEST_ASSERT_EQUAL_UINT64(1ull << 19, mon3->scope);
  TEST_ASSERT_EQUAL_STRING("monitors", mon3->group);
}

void test_a_sequence_never_overruns_the_buffer() {
  uint8_t out[3];
  size_t count = kvmHotkeySequence(*kvmProfileById("tesmart-dks202-m24"), *findAction("rgb-off"), out, sizeof(out));
  TEST_ASSERT_EQUAL_UINT32(3, count);
  TEST_ASSERT_EQUAL_UINT32(0, kvmHotkeySequence(*kvmProfileById("tesmart-dks202-m24"), *findAction("pc1"), out, 0));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_every_profile_is_well_formed);
  RUN_TEST(test_ids_are_unique_within_a_profile);
  RUN_TEST(test_profile_ids_are_unique);
  RUN_TEST(test_profiles_are_found_by_id);
  RUN_TEST(test_tesmart_profile_matches_the_manual);
  RUN_TEST(test_only_risky_actions_ask_for_confirmation);
  RUN_TEST(test_tesmart_hotkey_sequences);
  RUN_TEST(test_dks203_monitor_hotkeys);
  RUN_TEST(test_dks203_has_one_more_action_than_the_dks202);
  RUN_TEST(test_dks203_shares_the_dks202_ids_and_scope_bits);
  RUN_TEST(test_dks203_monitor_3_has_its_own_bit_past_the_log_scope);
  RUN_TEST(test_a_sequence_never_overruns_the_buffer);
  return UNITY_END();
}
