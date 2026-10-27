#include <unity.h>
#include <Preferences.h>
#include "auth/api_key_store.h"
#include "core/crypto_util.h"
#include "kvm/profiles.h"

static struct {
  template <typename... Args> void printf(const char *, Args...) {}
} Serial;

// Deterministic crypto doubles: these tests exercise persistence and revocation.
void randomBytes(uint8_t *out, size_t len) {
  static uint8_t next = 0;
  for (size_t i = 0; i < len; i++) out[i] = next++;
}
String toHex(const uint8_t *data, size_t len) {
  String out;
  const char *digits = "0123456789abcdef";
  for (size_t i = 0; i < len; i++) {
    out += digits[data[i] >> 4];
    out += digits[data[i] & 15];
  }
  return out;
}
void sha256(const uint8_t *data, size_t len, uint8_t out[SHA256_LEN]) {
  memset(out, 0, SHA256_LEN);
  for (size_t i = 0; i < len; i++) out[i % SHA256_LEN] ^= data[i];
}
bool constantTimeEqual(const uint8_t *a, const uint8_t *b, size_t len) { return !memcmp(a, b, len); }

#include "../../src/auth/api_key_store.cpp"

static KvmProfile target;
static String firstToken, secondToken, otherToken;
static ApiKeyInfo firstInfo, secondInfo, otherInfo;

void setUp() {
  Preferences::stored.clear();
  Preferences::failOpen = false;
  Preferences::failRemove.clear();
  apiKeyStoreLoad();
  target = kvmProfileAt(0);
  target.id = "key-target";
  kvmRegisterProfile(&target);
  TEST_ASSERT_EQUAL(KeyCreate::Ok, apiKeyCreate(target, "First", "admin", 1, 0, firstToken, firstInfo));
  TEST_ASSERT_EQUAL(KeyCreate::Ok, apiKeyCreate(target, "Second", "admin", 1, 0, secondToken, secondInfo));
  TEST_ASSERT_EQUAL(KeyCreate::Ok, apiKeyCreate(kvmProfileAt(0), "Other", "admin", 1, 0, otherToken, otherInfo));
}
void tearDown() { kvmUnregisterProfile(target.id); }

void test_profile_revocation_removes_every_matching_key_and_preserves_other_profiles() {
  TEST_ASSERT_TRUE(apiKeyRevokeForKvm(target.id));
  TEST_ASSERT_EQUAL_UINT(1, apiKeyCount());
  ApiKeyInfo info;
  TEST_ASSERT_FALSE(apiKeyVerify(firstToken, info));
  TEST_ASSERT_FALSE(apiKeyVerify(secondToken, info));
  TEST_ASSERT_TRUE(apiKeyVerify(otherToken, info));
  TEST_ASSERT_EQUAL_STRING(otherInfo.id, info.id);
  TEST_ASSERT_EQUAL_UINT(1, Preferences::stored.size());
}

void test_revocation_survives_reload_and_profile_reinstall() {
  TEST_ASSERT_TRUE(apiKeyRevokeForKvm(target.id));
  kvmUnregisterProfile(target.id);
  apiKeyStoreLoad();
  kvmRegisterProfile(&target);
  TEST_ASSERT_EQUAL_UINT(1, apiKeyCount());
  ApiKeyInfo info;
  TEST_ASSERT_FALSE(apiKeyVerify(firstToken, info));
  TEST_ASSERT_FALSE(apiKeyVerify(secondToken, info));
  TEST_ASSERT_TRUE(apiKeyVerify(otherToken, info));
}

void test_failed_persistent_delete_is_reported_and_does_not_hide_the_key() {
  Preferences::failRemove = "k0";
  TEST_ASSERT_FALSE(apiKeyRevokeForKvm(target.id));
  TEST_ASSERT_EQUAL_UINT(3, apiKeyCount());
  apiKeyStoreLoad();
  TEST_ASSERT_EQUAL_UINT(3, apiKeyCount());
  Preferences::failRemove.clear();
  TEST_ASSERT_TRUE(apiKeyRevokeForKvm(target.id));
  apiKeyStoreLoad();
  TEST_ASSERT_EQUAL_UINT(1, apiKeyCount());
}

void test_partially_completed_revocation_can_be_retried() {
  Preferences::failRemove = "k1";
  TEST_ASSERT_FALSE(apiKeyRevokeForKvm(target.id));
  TEST_ASSERT_EQUAL_UINT(2, apiKeyCount());
  Preferences::failRemove.clear();
  TEST_ASSERT_TRUE(apiKeyRevokeForKvm(target.id));
  TEST_ASSERT_EQUAL_UINT(1, apiKeyCount());
}

void test_unavailable_storage_prevents_revocation() {
  Preferences::failOpen = true;
  TEST_ASSERT_FALSE(apiKeyRevokeForKvm(target.id));
  TEST_ASSERT_EQUAL_UINT(3, apiKeyCount());
  Preferences::failOpen = false;
  apiKeyStoreLoad();
  TEST_ASSERT_EQUAL_UINT(3, apiKeyCount());
}

void test_profile_without_keys_is_a_successful_noop() {
  TEST_ASSERT_TRUE(apiKeyRevokeForKvm("no-such-profile"));
  TEST_ASSERT_EQUAL_UINT(3, apiKeyCount());
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_profile_revocation_removes_every_matching_key_and_preserves_other_profiles);
  RUN_TEST(test_revocation_survives_reload_and_profile_reinstall);
  RUN_TEST(test_failed_persistent_delete_is_reported_and_does_not_hide_the_key);
  RUN_TEST(test_partially_completed_revocation_can_be_retried);
  RUN_TEST(test_unavailable_storage_prevents_revocation);
  RUN_TEST(test_profile_without_keys_is_a_successful_noop);
  return UNITY_END();
}
