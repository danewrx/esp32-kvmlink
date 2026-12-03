#include <unity.h>
#include <Preferences.h>
#include "auth/user_store.h"
#include "core/crypto_util.h"

static struct {
  template <typename... Args> void printf(const char *, Args...) {}
} Serial;

void randomBytes(uint8_t *out, size_t len) { memset(out, 0x5a, len); }

bool pbkdf2Sha256(const char *password, size_t length, const uint8_t *, size_t, uint32_t,
                  uint8_t *out, size_t outLength) {
  memset(out, 0, outLength);
  for (size_t i = 0; i < length; i++) out[i % outLength] ^= password[i];
  return true;
}

bool constantTimeEqual(const uint8_t *a, const uint8_t *b, size_t len) { return !memcmp(a, b, len); }

#include "../../src/auth/user_store.cpp"

void setUp() {
  Preferences::stored.clear();
  Preferences::failOpen = false;
  Preferences::failRemove.clear();
  userStoreLoad();
  TEST_ASSERT_TRUE(userCreate("ExistingAdmin", "admin-password", Role::Admin));
}

void tearDown() {}

void test_upgrade_uses_existing_admin_and_mode_is_persistent() {
  userStoreLoad();
  TEST_ASSERT_FALSE(multiAccountEnabled());
  TEST_ASSERT_EQUAL_STRING("existingadmin", defaultAdminName().c_str());
  Role role;
  TEST_ASSERT_TRUE(userVerify(defaultAdminName(), "admin-password", &role));
  TEST_ASSERT_EQUAL(Role::Admin, role);
  TEST_ASSERT_TRUE(setMultiAccountEnabled(true));
  TEST_ASSERT_TRUE(userCreate("Guest", "guest-password", Role::Operator));
  TEST_ASSERT_EQUAL_UINT8(USER_RECORD_VERSION, Preferences::stored.at("u0").front());
  TEST_ASSERT_NOT_EQUAL(USER_RECORD_VERSION, Preferences::stored.at("u1").front());
  userStoreLoad();
  TEST_ASSERT_TRUE(multiAccountEnabled());
  TEST_ASSERT_TRUE(setMultiAccountEnabled(false));
  userStoreLoad();
  TEST_ASSERT_FALSE(multiAccountEnabled());
  TEST_ASSERT_TRUE(userRole("Guest", role));
  TEST_ASSERT_EQUAL(Role::Operator, role);
  userStoreReset();
  userStoreLoad();
  TEST_ASSERT_FALSE(multiAccountEnabled());
  TEST_ASSERT_EQUAL_UINT(0, userCount());
}

void test_edit_persists_password_and_name_as_one_record() {
  TEST_ASSERT_TRUE(userCreate("Guest", "guest-password", Role::Operator));
  TEST_ASSERT_FALSE(userUpdate("guest", "ExistingAdmin", "other-password"));
  TEST_ASSERT_TRUE(userUpdate("guest", "Lounge", ""));
  TEST_ASSERT_TRUE(userVerify("lounge", "guest-password"));
  TEST_ASSERT_TRUE(userUpdate("lounge", "Office", "updated-password"));
  userStoreLoad();
  Role role;
  TEST_ASSERT_FALSE(userRole("lounge", role));
  TEST_ASSERT_FALSE(userVerify("office", "guest-password"));
  TEST_ASSERT_TRUE(userVerify("Office", "updated-password", &role));
  TEST_ASSERT_EQUAL(Role::Operator, role);
}

void test_failed_writes_and_deletes_keep_the_previous_account() {
  TEST_ASSERT_TRUE(userCreate("guest", "guest-password", Role::Operator));
  Preferences::failOpen = true;
  TEST_ASSERT_FALSE(userUpdate("guest", "new-name", "new-password"));
  TEST_ASSERT_FALSE(setMultiAccountEnabled(true));
  TEST_ASSERT_FALSE(multiAccountEnabled());
  TEST_ASSERT_TRUE(userVerify("guest", "guest-password"));
  Preferences::failOpen = false;
  Preferences::failRemove = "u1";
  TEST_ASSERT_FALSE(userDelete("guest"));
  TEST_ASSERT_TRUE(userVerify("guest", "guest-password"));
  Preferences::failRemove.clear();
  TEST_ASSERT_TRUE(userDelete("guest"));
  userStoreLoad();
  Role role;
  TEST_ASSERT_FALSE(userRole("guest", role));
  TEST_ASSERT_TRUE(userVerify("existingadmin", "admin-password"));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_upgrade_uses_existing_admin_and_mode_is_persistent);
  RUN_TEST(test_edit_persists_password_and_name_as_one_record);
  RUN_TEST(test_failed_writes_and_deletes_keep_the_previous_account);
  return UNITY_END();
}
