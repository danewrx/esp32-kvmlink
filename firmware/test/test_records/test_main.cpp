#include <string.h>
#include <unity.h>
#include "auth/records.h"

void setUp() {}
void tearDown() {}

static UserRecordV0 oldUser() {
  UserRecordV0 r;
  memset(&r, 0, sizeof(r));
  strcpy(r.name, "dane");
  r.role = 1;
  r.iterations = 5000;
  for (size_t i = 0; i < sizeof(r.salt); i++) r.salt[i] = (uint8_t)(0x10 + i);
  for (size_t i = 0; i < sizeof(r.hash); i++) r.hash[i] = (uint8_t)(0xA0 + i);
  return r;
}

static KeyRecordV0 oldKey() {
  KeyRecordV0 r;
  memset(&r, 0, sizeof(r));
  strcpy(r.id, "0a1b2c3d");
  strcpy(r.name, "rofi menu \xc3\xa9");
  strcpy(r.owner, "dane");
  for (size_t i = 0; i < sizeof(r.hash); i++) r.hash[i] = (uint8_t)(0x40 + i);
  r.scopes = (1u << 0) | (1u << 18);
  r.created = 1700000123;
  r.expires = 1800000456;
  return r;
}

void test_user_record_keeps_every_field() {
  UserRecordV0 old = oldUser();
  UserRecord next = migrateUserRecord(old);
  TEST_ASSERT_EQUAL_UINT8(USER_RECORD_VERSION, next.version);
  TEST_ASSERT_EQUAL_STRING("dane", next.name);
  TEST_ASSERT_EQUAL_UINT8(1, next.role);
  TEST_ASSERT_EQUAL_UINT32(5000, next.iterations);
  TEST_ASSERT_EQUAL_MEMORY(old.salt, next.salt, sizeof(old.salt));
  TEST_ASSERT_EQUAL_MEMORY(old.hash, next.hash, sizeof(old.hash));
}

void test_key_record_keeps_every_field_and_widens_scopes() {
  KeyRecordV0 old = oldKey();
  KeyRecord next = migrateKeyRecord(old);
  TEST_ASSERT_EQUAL_UINT8(KEY_RECORD_VERSION, next.version);
  TEST_ASSERT_EQUAL_STRING(LEGACY_KEY_KVM, next.kvm);
  TEST_ASSERT_EQUAL_STRING("0a1b2c3d", next.id);
  TEST_ASSERT_EQUAL_STRING("rofi menu \xc3\xa9", next.name);
  TEST_ASSERT_EQUAL_STRING("dane", next.owner);
  TEST_ASSERT_EQUAL_MEMORY(old.hash, next.hash, sizeof(old.hash));
  TEST_ASSERT_EQUAL_UINT64((1ull << 0) | (1ull << 18), next.scopes);
  TEST_ASSERT_EQUAL_UINT32(1700000123, next.created);
  TEST_ASSERT_EQUAL_UINT32(1800000456, next.expires);
}

static KeyRecordV1 keyOfVersion1() {
  KeyRecordV1 r;
  memset(&r, 0, sizeof(r));
  r.version = 1;
  r.scopes = (1ull << 3) | (1ull << 40);
  r.created = 1700000999;
  r.expires = 0;
  strcpy(r.id, "ffeeddcc");
  strcpy(r.name, "stream deck");
  strcpy(r.owner, "admin");
  for (size_t i = 0; i < sizeof(r.hash); i++) r.hash[i] = (uint8_t)(0x70 + i);
  return r;
}

void test_version_1_keys_move_to_the_legacy_kvm_and_keep_every_field() {
  KeyRecordV1 old = keyOfVersion1();
  KeyRecord next = migrateKeyRecord(old);
  TEST_ASSERT_EQUAL_UINT8(KEY_RECORD_VERSION, next.version);
  TEST_ASSERT_EQUAL_STRING(LEGACY_KEY_KVM, next.kvm);
  TEST_ASSERT_EQUAL_UINT64((1ull << 3) | (1ull << 40), next.scopes);
  TEST_ASSERT_EQUAL_UINT32(1700000999, next.created);
  TEST_ASSERT_EQUAL_UINT32(0, next.expires);
  TEST_ASSERT_EQUAL_STRING("ffeeddcc", next.id);
  TEST_ASSERT_EQUAL_STRING("stream deck", next.name);
  TEST_ASSERT_EQUAL_STRING("admin", next.owner);
  TEST_ASSERT_EQUAL_MEMORY(old.hash, next.hash, sizeof(old.hash));
}

void test_the_legacy_kvm_is_a_valid_profile_id() {
  TEST_ASSERT_TRUE(strlen(LEGACY_KEY_KVM) > 0 && strlen(LEGACY_KEY_KVM) <= KVM_ID_MAX);
}

void test_high_scope_bits_survive_widening() {
  KeyRecordV0 old = oldKey();
  old.scopes = 0xFFFFFFFFu;
  KeyRecord next = migrateKeyRecord(old);
  TEST_ASSERT_EQUAL_UINT64(0xFFFFFFFFull, next.scopes);
}

void test_the_old_and_new_layouts_are_told_apart_by_size() {
  TEST_ASSERT_EQUAL_UINT32(88, sizeof(UserRecordV0));
  TEST_ASSERT_EQUAL_UINT32(152, sizeof(KeyRecordV0));
  TEST_ASSERT_TRUE(sizeof(UserRecord) != sizeof(UserRecordV0));
  TEST_ASSERT_TRUE(sizeof(KeyRecord) != sizeof(KeyRecordV0));
  TEST_ASSERT_EQUAL_UINT32(168, sizeof(KeyRecordV1));
  TEST_ASSERT_TRUE(sizeof(KeyRecord) != sizeof(KeyRecordV1));
  TEST_ASSERT_TRUE(sizeof(KeyRecordV0) != sizeof(KeyRecordV1));
}

void test_an_old_record_read_from_raw_bytes_migrates() {
  UserRecordV0 saved = oldUser();
  uint8_t blob[sizeof(UserRecordV0)];
  memcpy(blob, &saved, sizeof(blob));

  UserRecordV0 loaded;
  memcpy(&loaded, blob, sizeof(loaded));
  UserRecord next = migrateUserRecord(loaded);
  TEST_ASSERT_EQUAL_STRING("dane", next.name);
  TEST_ASSERT_EQUAL_UINT8(USER_RECORD_VERSION, next.version);
}

void test_migrating_does_not_read_past_the_name() {
  UserRecordV0 old = oldUser();
  memset(old.name, 'x', sizeof(old.name));
  old.name[sizeof(old.name) - 1] = '\0';
  UserRecord next = migrateUserRecord(old);
  TEST_ASSERT_EQUAL_UINT32(sizeof(old.name) - 1, strlen(next.name));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_user_record_keeps_every_field);
  RUN_TEST(test_key_record_keeps_every_field_and_widens_scopes);
  RUN_TEST(test_version_1_keys_move_to_the_legacy_kvm_and_keep_every_field);
  RUN_TEST(test_the_legacy_kvm_is_a_valid_profile_id);
  RUN_TEST(test_high_scope_bits_survive_widening);
  RUN_TEST(test_the_old_and_new_layouts_are_told_apart_by_size);
  RUN_TEST(test_an_old_record_read_from_raw_bytes_migrates);
  RUN_TEST(test_migrating_does_not_read_past_the_name);
  return UNITY_END();
}
