/**
 * @file test_json.c
 * @brief A JSON file of the store (nvs_store.md "Flow"): chunks appended at the file's length, the info that makes
 *        them part of it (length, CRC, count), what a failed write leaves, erase, reads, and two writers at once.
 */
#include <string.h>

#include "fake_nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "errtest.h"
#include "nvs_store.h"

#include "host_freertos.h"
#include "host_test.h"

static nvs_store_json_t s_file;

void setUp(void) {
  fake_nvs_reset();
  TEST_ASSERT_NULL(nvs_store_init("nvs"));
  TEST_ASSERT_NULL(nvs_store_json_open(&s_file, "nvs", "file"));
}

/** @brief The info the store keeps for the file (not the copy in s_file). */
static nvs_store_json_info_t stored_info(void) {
  nvs_store_json_info_t info = {0};
  uint32_t len = sizeof info;
  TEST_ASSERT_NULL(nvs_store_get(s_file.ns, "info", &info, &len));
  TEST_ASSERT_EQUAL_UINT32(10, len); /* packed: u32, u32, u16 */
  return info;
}

/** @brief Asserts that the value of `key` in the file's namespace is `want` (`len` bytes). */
static void assert_value(const char* key, const void* want, uint32_t len) {
  uint8_t buf[64];
  uint32_t got = sizeof buf;
  TEST_ASSERT_NULL(nvs_store_get(s_file.ns, key, buf, &got));
  TEST_ASSERT_EQUAL_UINT32(len, got);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, len);
}

/** @brief Asserts that the file's namespace has no value `key`. */
static void assert_no_value(const char* key) {
  uint32_t len = 0;
  err_h e = nvs_store_get(s_file.ns, key, NULL, &len);
  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NOT_FOUND, err_tag(e));
  err_free(e);
}

/** @brief Asserts an info's three fields. */
#define ASSERT_INFO(bytes_, crc_, chunks_, info)        \
  do {                                                  \
    const nvs_store_json_info_t i_ = (info);            \
    TEST_ASSERT_EQUAL_UINT32((bytes_), i_.bytes);       \
    TEST_ASSERT_EQUAL_HEX32((crc_), i_.crc32);          \
    TEST_ASSERT_EQUAL_UINT16((chunks_), i_.chunks);     \
  } while (0)

/** @brief Keeps an info for the file as if earlier chunks had been appended, and opens the file again. */
static void seed_info(uint32_t bytes, uint32_t crc, uint16_t chunks) {
  const nvs_store_json_info_t info = {.bytes = bytes, .crc32 = crc, .chunks = chunks};
  TEST_ASSERT_NULL(nvs_store_set(s_file.ns, "info", &info, sizeof info));
  TEST_ASSERT_NULL(nvs_store_json_open(&s_file, "nvs", "file"));
}

/* ---- open ------------------------------------------------------------------------------------------------------- */

void test_json_open_of_a_new_file_is_an_empty_file(void) {
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(CONFIG_ERRORS_POOL_BLOCKS, errtest_free_nodes(), "the not found was not freed");
  ASSERT_INFO(0, 0x00000000, 0, nvs_store_json_info(&s_file));
  assert_no_value("info"); /* nothing written by an open */
}

void test_json_open_of_a_kept_file_has_its_info(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  nvs_store_json_t again;
  memset(&again, 0xA5, sizeof again);

  TEST_ASSERT_NULL(nvs_store_json_open(&again, "nvs", "file"));

  TEST_ASSERT_EQUAL_UINT32(s_file.ns, again.ns);
  ASSERT_INFO(4, 0x9BE3E0A3, 1, nvs_store_json_info(&again));
}

void test_json_open_gives_back_an_error_of_the_store_other_than_not_found(void) {
  nvs_store_json_t file;
  fake_nvs_fail(FAKE_NVS_GET, 0);

  err_h e = nvs_store_json_open(&file, "nvs", "file");

  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  err_free(e);
}

void test_json_open_gives_back_the_error_of_the_namespaces_open(void) {
  nvs_store_json_t file;

  err_h e = nvs_store_json_open(&file, "no_partition", "file");

  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  TEST_ASSERT_EQUAL_HEX32(ESP_ERR_NVS_NOT_INITIALIZED, ERR_DATA(e, ERR_ESP_ERR)->code);
  err_free(e);
}

/* ---- append ----------------------------------------------------------------------------------------------------- */

void test_json_append_keeps_the_chunk_and_the_info_with_its_length_crc_and_count(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));

  assert_value("c0", "1234", 4);
  ASSERT_INFO(4, 0x9BE3E0A3, 1, stored_info());
  ASSERT_INFO(4, 0x9BE3E0A3, 1, nvs_store_json_info(&s_file));
}

void test_json_append_of_a_second_chunk_goes_on_with_the_length_and_the_crc(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));

  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 4, (const uint8_t*)"56789", 5));

  assert_value("c0", "1234", 4);
  assert_value("c1", "56789", 5);
  ASSERT_INFO(9, 0xCBF43926, 2, stored_info()); /* the CRC of "123456789" */
}

void test_json_append_writes_the_chunk_before_the_info(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  TEST_ASSERT_EQUAL_UINT32(2, fake_nvs_calls(FAKE_NVS_SET));
  fake_nvs_fail(FAKE_NVS_SET, 1); /* the second write of the next append */

  err_h e = nvs_store_json_append(&s_file, 4, (const uint8_t*)"56789", 5);

  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  err_free(e);
  assert_value("c1", "56789", 5);                    /* the chunk was written... */
  ASSERT_INFO(4, 0x9BE3E0A3, 1, stored_info());     /* ...but the file did not take it */
  ASSERT_INFO(4, 0x9BE3E0A3, 1, nvs_store_json_info(&s_file));
}

void test_json_append_whose_chunk_write_fails_leaves_the_file_as_it_was(void) {
  fake_nvs_fail(FAKE_NVS_SET, 0);

  err_h e = nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4);

  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  err_free(e);
  assert_no_value("c0");
  assert_no_value("info");
  ASSERT_INFO(0, 0x00000000, 0, nvs_store_json_info(&s_file));
}

void test_json_append_after_a_failed_one_takes_the_same_offset_again(void) {
  fake_nvs_fail(FAKE_NVS_SET, 1); /* the info */
  err_h e = nvs_store_json_append(&s_file, 0, (const uint8_t*)"abcde", 5);
  err_free(e);

  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));

  assert_value("c0", "1234", 4);
  ASSERT_INFO(4, 0x9BE3E0A3, 1, stored_info());
}

void test_json_append_at_an_offset_other_than_the_length_is_refused(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  const uint32_t writes = fake_nvs_calls(FAKE_NVS_SET);

  err_h again = nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4); /* the chunk sent twice */
  err_h ahead = nvs_store_json_append(&s_file, 5, (const uint8_t*)"x", 1);

  TEST_ASSERT_EQUAL_HEX32(ERR_BAD_OFFSET, err_tag(again));
  TEST_ASSERT_EQUAL_UINT32(0, ERR_DATA(again, ERR_BAD_OFFSET)->got);
  TEST_ASSERT_EQUAL_UINT32(4, ERR_DATA(again, ERR_BAD_OFFSET)->want);
  TEST_ASSERT_EQUAL_HEX32(ERR_BAD_OFFSET, err_tag(ahead));
  TEST_ASSERT_EQUAL_UINT32(5, ERR_DATA(ahead, ERR_BAD_OFFSET)->got);
  err_free(again);
  err_free(ahead);
  TEST_ASSERT_EQUAL_UINT32(writes, fake_nvs_calls(FAKE_NVS_SET)); /* nothing written */
  ASSERT_INFO(4, 0x9BE3E0A3, 1, stored_info());
}

void test_json_append_of_no_data_or_no_bytes_is_bad_arg(void) {
  err_h none = nvs_store_json_append(&s_file, 0, NULL, 4);
  err_h empty = nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 0);

  TEST_ASSERT_EQUAL_HEX32(ERR_BAD_ARG, err_tag(none));
  TEST_ASSERT_EQUAL_HEX32(ERR_BAD_ARG, err_tag(empty));
  err_free(none);
  err_free(empty);
  TEST_ASSERT_EQUAL_UINT32(0, fake_nvs_calls(FAKE_NVS_SET));
}

void test_json_append_of_the_last_chunk_a_count_holds_has_the_longest_key(void) {
  seed_info(100, 0x12345678, 65534);

  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 100, (const uint8_t*)"abc", 3));

  assert_value("c65534", "abc", 3);
  TEST_ASSERT_EQUAL_UINT16(65535, stored_info().chunks);
  TEST_ASSERT_EQUAL_UINT32(103, stored_info().bytes);
}

void test_json_append_to_a_file_with_every_chunk_it_can_have_is_full(void) {
  seed_info(100, 0x12345678, 65535);

  err_h e = nvs_store_json_append(&s_file, 100, (const uint8_t*)"abc", 3);

  TEST_ASSERT_EQUAL_HEX32(ERR_FULL, err_tag(e));
  TEST_ASSERT_EQUAL_UINT16(65535, ERR_DATA(e, ERR_FULL)->max);
  err_free(e);
  ASSERT_INFO(100, 0x12345678, 65535, stored_info());
}

void test_json_append_goes_on_with_the_crc_of_a_kept_file(void) {
  seed_info(4, 0x9BE3E0A3, 1); /* as if "1234" had been appended */

  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 4, (const uint8_t*)"56789", 5));

  assert_value("c1", "56789", 5);
  ASSERT_INFO(9, 0xCBF43926, 2, stored_info());
}

/* ---- erase ------------------------------------------------------------------------------------------------------ */

void test_json_erase_empties_the_file(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 4, (const uint8_t*)"56789", 5));

  TEST_ASSERT_NULL(nvs_store_json_erase(&s_file));

  ASSERT_INFO(0, 0x00000000, 0, nvs_store_json_info(&s_file));
  assert_no_value("info");
  assert_no_value("c0");
  assert_no_value("c1");
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"abc", 3)); /* replace: erase, then append */
  ASSERT_INFO(3, 0x352441C2, 1, stored_info());
}

void test_json_erase_that_fails_keeps_the_file(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  fake_nvs_fail(FAKE_NVS_ERASE, 0);

  err_h e = nvs_store_json_erase(&s_file);

  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  err_free(e);
  ASSERT_INFO(4, 0x9BE3E0A3, 1, nvs_store_json_info(&s_file));
}

/* ---- read ------------------------------------------------------------------------------------------------------- */

void test_json_get_reads_a_chunk_and_its_length(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 4, (const uint8_t*)"56789", 5));
  uint8_t buf[16] = {0};
  uint32_t len = 0;

  TEST_ASSERT_NULL(nvs_store_json_get(&s_file, 1, buf, sizeof buf, &len));

  TEST_ASSERT_EQUAL_UINT32(5, len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY("56789", buf, 5);
}

void test_json_get_past_the_last_chunk_is_no_chunk(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4));
  uint8_t buf[16];
  uint32_t len = 0;

  err_h e = nvs_store_json_get(&s_file, 1, buf, sizeof buf, &len);

  TEST_ASSERT_EQUAL_HEX32(ERR_NVS_NO_CHUNK, err_tag(e));
  TEST_ASSERT_EQUAL_UINT16(1, ERR_DATA(e, ERR_NVS_NO_CHUNK)->chunk);
  err_free(e);
  TEST_ASSERT_EQUAL_UINT32(1, fake_nvs_calls(FAKE_NVS_GET)); /* only the open's, of the info: no read */
}

void test_json_get_into_a_buffer_smaller_than_the_chunk_is_the_stores_error(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"56789", 5));
  uint8_t buf[16];
  uint32_t len = 0;

  err_h e = nvs_store_json_get(&s_file, 0, buf, 4, &len);

  TEST_ASSERT_EQUAL_HEX32(ERR_ESP_ERR, err_tag(e));
  TEST_ASSERT_EQUAL_HEX32(ESP_ERR_NVS_INVALID_LENGTH, ERR_DATA(e, ERR_ESP_ERR)->code);
  err_free(e);
}

void test_json_get_of_a_chunk_exactly_the_buffers_size_fits(void) {
  TEST_ASSERT_NULL(nvs_store_json_append(&s_file, 0, (const uint8_t*)"56789", 5));
  uint8_t buf[5];
  uint32_t len = 0;

  TEST_ASSERT_NULL(nvs_store_json_get(&s_file, 0, buf, sizeof buf, &len));

  TEST_ASSERT_EQUAL_UINT32(5, len);
}

/* ---- two writers ------------------------------------------------------------------------------------------------ */

static err_h s_results[2];

static void writer(void* arg) {
  const uintptr_t i = (uintptr_t)arg;
  s_results[i] = nvs_store_json_append(&s_file, 0, (const uint8_t*)(i == 0 ? "1234" : "abcde"), i == 0 ? 4 : 5);
  vTaskDelete(NULL);
}

void test_json_append_by_two_tasks_at_once_takes_one_chunk_and_refuses_the_other(void) {
  fake_nvs_write_ticks(5); /* a write blocks: the other task runs meanwhile */
  TaskHandle_t first, second;
  TEST_ASSERT_EQUAL(pdPASS, xTaskCreate(writer, "w0", 4096, (void*)0, 5, &first));
  TEST_ASSERT_EQUAL(pdPASS, xTaskCreate(writer, "w1", 4096, (void*)1, 5, &second));

  host_ms(50);

  TEST_ASSERT_TRUE(host_task_ended(first));
  TEST_ASSERT_TRUE(host_task_ended(second));
  TEST_ASSERT_NULL(s_results[0]); /* the first to take the file */
  TEST_ASSERT_EQUAL_HEX32(ERR_BAD_OFFSET, err_tag(s_results[1]));
  TEST_ASSERT_EQUAL_UINT32(4, ERR_DATA(s_results[1], ERR_BAD_OFFSET)->want);
  err_free(s_results[1]);
  assert_value("c0", "1234", 4);
  ASSERT_INFO(4, 0x9BE3E0A3, 1, stored_info());
}

/* ---- a reader or an eraser while a writer holds the file -------------------------------------------------------- */

static void append_1234(void* arg) {
  (void)arg;
  s_results[0] = nvs_store_json_append(&s_file, 0, (const uint8_t*)"1234", 4);
  vTaskDelete(NULL);
}

static nvs_store_json_info_t s_seen_info;
static err_h s_seen_err;
static uint8_t s_seen[8];
static uint32_t s_seen_len;

static void read_info(void* arg) {
  (void)arg;
  s_seen_info = nvs_store_json_info(&s_file);
  vTaskDelete(NULL);
}

static void read_chunk0(void* arg) {
  (void)arg;
  s_seen_err = nvs_store_json_get(&s_file, 0, s_seen, sizeof s_seen, &s_seen_len);
  vTaskDelete(NULL);
}

static void erase_file(void* arg) {
  (void)arg;
  s_seen_err = nvs_store_json_erase(&s_file);
  vTaskDelete(NULL);
}

/**
 * @brief Starts an append of "1234" whose writes block, then `other` while the append is between them, and lets both
 *        end. The append is under way when `other` starts: its chunk is not kept yet.
 */
static void during_an_append(TaskFunction_t other) {
  fake_nvs_write_ticks(5);
  TaskHandle_t writer_h, other_h;
  TEST_ASSERT_EQUAL(pdPASS, xTaskCreate(append_1234, "w", 4096, NULL, 5, &writer_h));
  host_ms(2);
  TEST_ASSERT_FALSE(host_task_ended(writer_h)); /* blocked in its chunk's write */
  assert_no_value("c0");
  TEST_ASSERT_EQUAL(pdPASS, xTaskCreate(other, "o", 4096, NULL, 5, &other_h));
  host_ms(50);
  TEST_ASSERT_TRUE(host_task_ended(writer_h));
  TEST_ASSERT_TRUE(host_task_ended(other_h));
  TEST_ASSERT_NULL(s_results[0]);
}

void test_json_info_waits_for_an_append_under_way(void) {
  s_seen_info = (nvs_store_json_info_t){.bytes = 99};

  during_an_append(read_info);

  ASSERT_INFO(4, 0x9BE3E0A3, 1, s_seen_info); /* the file the append left, not the one it found */
}

void test_json_get_waits_for_an_append_under_way(void) {
  s_seen_len = 0;

  during_an_append(read_chunk0);

  TEST_ASSERT_NULL(s_seen_err); /* chunk 0 is the file's once the append ends */
  TEST_ASSERT_EQUAL_UINT32(4, s_seen_len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY("1234", s_seen, 4);
}

void test_json_erase_waits_for_an_append_under_way_and_takes_its_chunk(void) {
  during_an_append(erase_file);

  TEST_ASSERT_NULL(s_seen_err);
  ASSERT_INFO(0, 0x00000000, 0, nvs_store_json_info(&s_file));
  assert_no_value("c0");
  assert_no_value("info");
}
