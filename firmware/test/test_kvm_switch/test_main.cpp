#include <string.h>
#include <unity.h>
#include "auth/scopes.h"
#include "kvm/actions.h"
#include "kvm/hid_keys.h"
#include "kvm/profiles.h"

// A KVM that exists only in these tests, with different actions and groups from the TESmart one.
static const KvmGroup ODD_GROUPS[] = {
  {"ports", "Ports"},
  {"extras", "Extras"},
};

static const Action ODD_ACTIONS[] = {
  {"port1", "Port 1", "ports", HID_LCTRL, {HID_1}, KVM_SCOPE(0)},
  {"port2", "Port 2", "ports", HID_LCTRL, {HID_2}, KVM_SCOPE(1)},
  {"reset", "Reset", "extras", HID_LALT, {HID_F2, HID_F4}, KVM_SCOPE(2), "Really reset?"},
  {"pc1", "Also called pc1", "extras", HID_LALT, {HID_1}, KVM_SCOPE(40)},
};

static const KvmProfile ODD = {
  "odd-kvm", "Odd KVM", KvmControl::UsbHotkeys, {3, 20, 30},
  ODD_GROUPS, 2, ODD_ACTIONS, 4,
};

static const KvmProfile SECOND = {
  "second-kvm", "Second KVM", KvmControl::UsbHotkeys, {2, 50, 80},
  ODD_GROUPS, 2, ODD_ACTIONS, 3,
};

// How many profiles are built in; the tests add and remove others
static size_t BUILT_IN = 0;

void setUp() {
  kvmUnregisterProfile("odd-kvm");
  kvmUnregisterProfile("second-kvm");
  kvmSelectProfile("tesmart-dks202-m24");
}
void tearDown() {}

void test_register_and_find_a_profile() {
  size_t before = kvmProfileCount();
  TEST_ASSERT_TRUE(kvmRegisterProfile(&ODD));
  TEST_ASSERT_EQUAL_UINT32(before + 1, kvmProfileCount());
  TEST_ASSERT_EQUAL_PTR(&ODD, kvmProfileById("odd-kvm"));
  TEST_ASSERT_EQUAL_STRING("tesmart-dks202-m24", kvmProfileAt(0).id);
}

void test_a_duplicate_id_is_refused() {
  TEST_ASSERT_TRUE(kvmRegisterProfile(&ODD));
  TEST_ASSERT_FALSE(kvmRegisterProfile(&ODD));
  TEST_ASSERT_FALSE(kvmRegisterProfile(kvmProfileById("tesmart-dks202-m24")));
}

void test_the_list_has_a_limit() {
  static KvmProfile extra[KVM_MAX_PROFILES];
  static char ids[KVM_MAX_PROFILES][16];
  size_t added = 0;
  for (size_t i = 0; i < KVM_MAX_PROFILES + 2; i++) {
    extra[i % KVM_MAX_PROFILES] = ODD;
    snprintf(ids[i % KVM_MAX_PROFILES], sizeof(ids[0]), "fill-%u", (unsigned)i);
    extra[i % KVM_MAX_PROFILES].id = ids[i % KVM_MAX_PROFILES];
    if (kvmRegisterProfile(&extra[i % KVM_MAX_PROFILES])) added++;
  }
  TEST_ASSERT_EQUAL_UINT32(KVM_MAX_PROFILES, kvmProfileCount());
  TEST_ASSERT_TRUE(added < KVM_MAX_PROFILES + 2);
  for (size_t i = 0; i < KVM_MAX_PROFILES + 2; i++) {
    char id[16];
    snprintf(id, sizeof(id), "fill-%u", (unsigned)i);
    kvmUnregisterProfile(id);
  }
  TEST_ASSERT_EQUAL_UINT32(BUILT_IN, kvmProfileCount());
}

void test_switching_changes_the_actions() {
  kvmRegisterProfile(&ODD);
  TEST_ASSERT_EQUAL_UINT32(18, actionCount());
  TEST_ASSERT_TRUE(kvmSelectProfile("odd-kvm"));
  TEST_ASSERT_EQUAL_STRING("odd-kvm", kvmProfile().id);
  TEST_ASSERT_EQUAL_UINT32(4, actionCount());
  TEST_ASSERT_NOT_NULL(findAction("port1"));
  TEST_ASSERT_NULL(findAction("focus"));
  TEST_ASSERT_EQUAL_STRING("Ports", actionGroupLabel(*findAction("port1")));
  TEST_ASSERT_TRUE(kvmSelectProfile("tesmart-dks202-m24"));
  TEST_ASSERT_EQUAL_UINT32(18, actionCount());
  TEST_ASSERT_NULL(findAction("port1"));
}

void test_switching_to_an_unknown_profile_changes_nothing() {
  TEST_ASSERT_FALSE(kvmSelectProfile("nope"));
  TEST_ASSERT_EQUAL_STRING("tesmart-dks202-m24", kvmProfile().id);
}

// Scope names, groups and masks follow the KVM in use
void test_scopes_follow_the_selected_profile() {
  kvmRegisterProfile(&ODD);
  uint64_t tesmartAll = scopeActionsAll();
  TEST_ASSERT_EQUAL_UINT64(0x3FFFF, tesmartAll);
  TEST_ASSERT_EQUAL_UINT32(5, scopeGroupCount());

  kvmSelectProfile("odd-kvm");
  TEST_ASSERT_EQUAL_UINT64((1ull << 0) | (1ull << 1) | (1ull << 2) | (1ull << 40), scopeActionsAll());
  TEST_ASSERT_EQUAL_UINT32(2, scopeGroupCount());
  TEST_ASSERT_EQUAL_STRING("actions:ports", scopeGroup(0).name);
  TEST_ASSERT_EQUAL_STRING("Ports", scopeGroup(0).label);
  TEST_ASSERT_EQUAL_UINT64((1ull << 0) | (1ull << 1), scopeGroup(0).mask);
  TEST_ASSERT_EQUAL_UINT64((1ull << 2) | (1ull << 40), scopeGroup(1).mask);
  TEST_ASSERT_EQUAL_STRING("actions:reset", scopeName(1ull << 2));
  TEST_ASSERT_EQUAL_STRING("", scopeName(1ull << 9));   // bit 9 was km-mode on the TESmart
  TEST_ASSERT_EQUAL_UINT64(scopeActionsAll() | SCOPE_LOG_READ, scopeAll());

  kvmSelectProfile("tesmart-dks202-m24");
  TEST_ASSERT_EQUAL_UINT64(tesmartAll, scopeActionsAll());
  TEST_ASSERT_EQUAL_STRING("actions:km-mode", scopeName(1ull << 9));
  TEST_ASSERT_EQUAL_STRING("", scopeName(1ull << 40));
}

void test_scope_names_parse_against_the_selected_profile() {
  kvmRegisterProfile(&ODD);
  kvmSelectProfile("odd-kvm");
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_TRUE(scopesFromNames("actions:ports,actions:reset", mask, bad));
  TEST_ASSERT_EQUAL_UINT64((1ull << 0) | (1ull << 1) | (1ull << 2), mask);
  TEST_ASSERT_FALSE(scopesFromNames("actions:focus", mask, bad));
  TEST_ASSERT_EQUAL_STRING("actions:focus", bad.c_str());
  TEST_ASSERT_TRUE(scopesFromNames("actions", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(scopeActionsAll(), mask);
}

void test_the_same_id_can_have_different_scope_bits() {
  kvmRegisterProfile(&ODD);
  uint64_t tesmartPc1 = findAction("pc1")->scope;
  kvmSelectProfile("odd-kvm");
  TEST_ASSERT_TRUE(findAction("pc1")->scope != tesmartPc1);
}

void test_removing_the_profile_in_use_falls_back_to_the_default() {
  kvmRegisterProfile(&ODD);
  kvmSelectProfile("odd-kvm");
  TEST_ASSERT_TRUE(kvmUnregisterProfile("odd-kvm"));
  TEST_ASSERT_EQUAL_STRING("tesmart-dks202-m24", kvmProfile().id);
  TEST_ASSERT_NULL(kvmProfileById("odd-kvm"));
  TEST_ASSERT_EQUAL_UINT32(18, actionCount());
}

void test_removing_another_profile_keeps_the_one_in_use() {
  kvmRegisterProfile(&ODD);
  kvmRegisterProfile(&SECOND);
  kvmSelectProfile("second-kvm");
  TEST_ASSERT_TRUE(kvmUnregisterProfile("odd-kvm"));
  TEST_ASSERT_EQUAL_STRING("second-kvm", kvmProfile().id);
  TEST_ASSERT_EQUAL_UINT32(3, actionCount());
}

void test_the_default_cannot_be_removed() {
  TEST_ASSERT_FALSE(kvmUnregisterProfile("tesmart-dks202-m24"));
  TEST_ASSERT_FALSE(kvmUnregisterProfile("nope"));
  TEST_ASSERT_EQUAL_UINT32(BUILT_IN, kvmProfileCount());
}

void test_editing_a_profile_in_use_rebuilds_the_scopes() {
  static Action actions[2] = {
    {"one", "One", "ports", HID_LCTRL, {HID_1}, KVM_SCOPE(0)},
    {"two", "Two", "ports", HID_LCTRL, {HID_2}, KVM_SCOPE(1)},
  };
  static KvmProfile editable = {"editable-kvm", "Editable", KvmControl::UsbHotkeys, {2, 50, 80}, ODD_GROUPS, 2, actions, 2};
  kvmRegisterProfile(&editable);
  kvmSelectProfile("editable-kvm");
  TEST_ASSERT_EQUAL_UINT64(0x3, scopeActionsAll());

  actions[1].scope = KVM_SCOPE(5);
  uint32_t before = kvmProfileRevision();
  kvmProfileChanged();
  TEST_ASSERT_TRUE(kvmProfileRevision() != before);
  TEST_ASSERT_EQUAL_UINT64(0x21, scopeActionsAll());
  TEST_ASSERT_EQUAL_STRING("actions:two", scopeName(KVM_SCOPE(5)));

  kvmSelectProfile("tesmart-dks202-m24");
  kvmUnregisterProfile("editable-kvm");
}

void test_replacing_a_profile_keeps_selection_and_rebuilds_actions() {
  static KvmProfile replacement = ODD;
  replacement.actionCount = 1;
  TEST_ASSERT_TRUE(kvmRegisterProfile(&ODD));
  TEST_ASSERT_TRUE(kvmSelectProfile(ODD.id));
  TEST_ASSERT_NOT_NULL(findAction("port2"));
  TEST_ASSERT_TRUE(kvmReplaceProfile(&replacement));
  TEST_ASSERT_EQUAL_PTR(&replacement, &kvmProfile());
  TEST_ASSERT_NULL(findAction("port2"));
  TEST_ASSERT_EQUAL_UINT64(KVM_SCOPE(0), scopeActionsAll());
  TEST_ASSERT_FALSE(kvmReplaceProfile(&kvmProfileAt(0)));
}

void test_scopes_can_target_an_inactive_profile_without_switching() {
  TEST_ASSERT_TRUE(kvmRegisterProfile(&ODD));
  const KvmProfile *active = &kvmProfile();
  uint32_t revision = kvmProfileRevision();
  uint64_t activeMask = scopeAll();
  size_t activeGroups = scopeGroupCount();
  uint64_t mask = 0;
  String bad;
  TEST_ASSERT_TRUE(scopesFromNames(ODD, "actions:pc1", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(KVM_SCOPE(40), mask);
  TEST_ASSERT_TRUE(scopesFromNames(ODD, "actions:ports,log:read", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(KVM_SCOPE(0) | KVM_SCOPE(1) | SCOPE_LOG_READ, mask);
  TEST_ASSERT_TRUE(scopesFromNames(ODD, "actions", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(KVM_SCOPE(0) | KVM_SCOPE(1) | KVM_SCOPE(2) | KVM_SCOPE(40), mask);
  TEST_ASSERT_EQUAL_UINT64(mask, scopeActionsAll(ODD));
  TEST_ASSERT_EQUAL_UINT64(mask | SCOPE_LOG_READ, scopeAll(ODD));
  String names;
  appendScopeNamesJson(ODD, names, KVM_SCOPE(40) | SCOPE_LOG_READ);
  TEST_ASSERT_EQUAL_STRING("\"log:read\",\"actions:pc1\"", names.c_str());
  TEST_ASSERT_FALSE(scopesFromNames(ODD, "actions:mon1", mask, bad));
  TEST_ASSERT_EQUAL_STRING("actions:mon1", bad.c_str());
  TEST_ASSERT_EQUAL_PTR(active, &kvmProfile());
  TEST_ASSERT_EQUAL_UINT32(revision, kvmProfileRevision());
  TEST_ASSERT_EQUAL_UINT64(activeMask, scopeAll());
  TEST_ASSERT_EQUAL_UINT32(activeGroups, scopeGroupCount());
  TEST_ASSERT_EQUAL_STRING("actions:pc1", scopeName(KVM_SCOPE(0)));
  TEST_ASSERT_TRUE(scopesFromNames("actions:pc1", mask, bad));
  TEST_ASSERT_EQUAL_UINT64(KVM_SCOPE(0), mask);
}

int main(int, char **) {
  BUILT_IN = kvmProfileCount();
  UNITY_BEGIN();
  RUN_TEST(test_register_and_find_a_profile);
  RUN_TEST(test_replacing_a_profile_keeps_selection_and_rebuilds_actions);
  RUN_TEST(test_a_duplicate_id_is_refused);
  RUN_TEST(test_the_list_has_a_limit);
  RUN_TEST(test_switching_changes_the_actions);
  RUN_TEST(test_switching_to_an_unknown_profile_changes_nothing);
  RUN_TEST(test_scopes_follow_the_selected_profile);
  RUN_TEST(test_scope_names_parse_against_the_selected_profile);
  RUN_TEST(test_the_same_id_can_have_different_scope_bits);
  RUN_TEST(test_scopes_can_target_an_inactive_profile_without_switching);
  RUN_TEST(test_removing_the_profile_in_use_falls_back_to_the_default);
  RUN_TEST(test_removing_another_profile_keeps_the_one_in_use);
  RUN_TEST(test_the_default_cannot_be_removed);
  RUN_TEST(test_editing_a_profile_in_use_rebuilds_the_scopes);
  return UNITY_END();
}
