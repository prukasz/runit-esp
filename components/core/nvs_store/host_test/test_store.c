/**
 * @file test_store.c
 * @brief The store's calls (nvs_store.h): each one reaches the build's implementation with its arguments and gives back
 *        its answer, its error too. The implementation here is the RAM one (fake_nvs_ram.c).
 */
#include <string.h>

#include "fake_nvs.h"
#include "nvs_store.h"

#include "host_test.h"

static nvs_store_ns_t s_ns;

void setUp(void) {
  fake_nvs_reset();
  TEST_ASSERT_NULL(nvs_store_init("nvs"));
  TEST_ASSERT_NULL(nvs_store_open("nvs", "space", &s_ns));
}

/** @brief The esp_err_t of an ERR_ESP_ERR node, freed; fails the test on another tag. */
static esp_err_t esp_code(err_h e) {
  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  const esp_err_t code = ERR_DATA(e, ERR_ESP_ERR)->code;
  err_free(e);
  return code;
}

void test_nvs_store_set_then_get_gives_the_value_back(void) {
  static const uint8_t value[] = {1, 2, 3, 4, 5};
  uint8_t buf[8] = {0};
  uint32_t len = sizeof buf;

  TEST_ASSERT_NULL(nvs_store_set(s_ns, "key", value, sizeof value));
  TEST_ASSERT_NULL(nvs_store_get(s_ns, "key", buf, &len));

  TEST_ASSERT_EQUAL_UINT32(5, len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(value, buf, sizeof value);
}

void test_nvs_store_get_without_a_buffer_gives_the_size(void) {
  static const uint8_t value[] = {1, 2, 3};
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "key", value, sizeof value));
  uint32_t len = 0;

  TEST_ASSERT_NULL(nvs_store_get(s_ns, "key", NULL, &len));

  TEST_ASSERT_EQUAL_UINT32(3, len);
}

void test_nvs_store_get_of_a_key_not_there_is_not_found(void) {
  uint32_t len = 4;

  err_h e = nvs_store_get(s_ns, "none", NULL, &len);

  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NOT_FOUND, err_tag(e));
  err_free(e);
}

void test_nvs_store_namespaces_keep_their_own_values(void) {
  nvs_store_ns_t other;
  TEST_ASSERT_NULL(nvs_store_open("nvs", "other", &other));
  const uint8_t one = 1, two = 2;
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "key", &one, 1));
  TEST_ASSERT_NULL(nvs_store_set(other, "key", &two, 1));

  uint8_t got = 0;
  uint32_t len = 1;
  TEST_ASSERT_NULL(nvs_store_get(s_ns, "key", &got, &len));

  TEST_ASSERT_EQUAL_UINT8(1, got);
  TEST_ASSERT_NOT_EQUAL(s_ns, other);
}

void test_nvs_store_erase_of_a_key_takes_only_it(void) {
  const uint8_t v = 7;
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "a", &v, 1));
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "b", &v, 1));

  TEST_ASSERT_NULL(nvs_store_erase(s_ns, "a"));

  uint32_t len = 1;
  err_h gone = nvs_store_get(s_ns, "a", NULL, &len);
  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NOT_FOUND, err_tag(gone));
  err_free(gone);
  TEST_ASSERT_NULL(nvs_store_get(s_ns, "b", NULL, &len));
}

void test_nvs_store_erase_of_no_key_takes_every_value_of_the_namespace(void) {
  const uint8_t v = 7;
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "a", &v, 1));
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "b", &v, 1));

  TEST_ASSERT_NULL(nvs_store_erase(s_ns, NULL));

  uint32_t len = 1;
  err_h a = nvs_store_get(s_ns, "a", NULL, &len);
  err_h b = nvs_store_get(s_ns, "b", NULL, &len);
  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NOT_FOUND, err_tag(a));
  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NOT_FOUND, err_tag(b));
  err_free(a);
  err_free(b);
}

void test_nvs_store_erase_of_a_key_not_there_is_not_found(void) {
  err_h e = nvs_store_erase(s_ns, "none");

  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NOT_FOUND, err_tag(e));
  err_free(e);
}

/** @brief Collects the keys nvs_store_keys gives, joined by commas, into the string ctx points to. */
static void collect(const char* key, void* ctx) {
  char* out = ctx;
  if (out[0] != '\0') {
    strcat(out, ",");
  }
  strcat(out, key);
}

void test_nvs_store_keys_calls_back_with_each_key_and_the_ctx(void) {
  const uint8_t v = 7;
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "a", &v, 1));
  TEST_ASSERT_NULL(nvs_store_set(s_ns, "bb", &v, 1));
  char keys[32] = "";

  TEST_ASSERT_NULL(nvs_store_keys(s_ns, collect, keys));

  TEST_ASSERT_EQUAL_STRING("a,bb", keys);
}

void test_nvs_store_open_of_a_partition_not_initialised_is_the_implementations_error(void) {
  nvs_store_ns_t ns;

  TEST_ASSERT_EQUAL_HEX32(ESP_ERR_NVS_NOT_INITIALIZED, esp_code(nvs_store_open("other", "space", &ns)));
  TEST_ASSERT_NULL(nvs_store_init("other"));
  TEST_ASSERT_NULL(nvs_store_open("other", "space", &ns));
}

void test_nvs_store_every_call_gives_back_the_implementations_error(void) {
  uint32_t len = 1;
  const uint8_t v = 1;
  nvs_store_ns_t ns;
  for (int call = 0; call < FAKE_NVS_CALLS; call++) {
    fake_nvs_fail((fake_nvs_call_e)call, 0);
  }

  TEST_ASSERT_EQUAL_HEX32(ESP_FAIL, esp_code(nvs_store_init("nvs")));
  TEST_ASSERT_EQUAL_HEX32(ESP_FAIL, esp_code(nvs_store_open("nvs", "space", &ns)));
  TEST_ASSERT_EQUAL_HEX32(ESP_FAIL, esp_code(nvs_store_get(s_ns, "a", NULL, &len)));
  TEST_ASSERT_EQUAL_HEX32(ESP_FAIL, esp_code(nvs_store_set(s_ns, "a", &v, 1)));
  TEST_ASSERT_EQUAL_HEX32(ESP_FAIL, esp_code(nvs_store_erase(s_ns, NULL)));
  TEST_ASSERT_EQUAL_HEX32(ESP_FAIL, esp_code(nvs_store_keys(s_ns, collect, NULL)));
}
