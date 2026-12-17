/**
 * @file test_log.c
 * @brief Logging (src/host_log.c): the filters, the lines kept for the test, and the vprintf hook.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"

#include "host_test.h"

static const char* TAG = "unit";

void test_log_keeps_tag_level_and_text_without_the_line_end(void) {
  ESP_LOGW(TAG, "speed %d of %d\n", 3, 9);

  TEST_ASSERT_EQUAL_size_t(1, host_log_count());
  const host_log_line_t* line = host_log_at(0);
  TEST_ASSERT_EQUAL(ESP_LOG_WARN, line->level);
  TEST_ASSERT_EQUAL_STRING("unit", line->tag);
  TEST_ASSERT_EQUAL_STRING("speed 3 of 9", line->text);
}

void test_log_drops_lines_above_the_default_level(void) {
  /* CONFIG_LOG_DEFAULT_LEVEL and CONFIG_LOG_MAXIMUM_LEVEL are 3 (info) in both sdkconfigs */
  ESP_LOGI(TAG, "kept");
  ESP_LOGD(TAG, "dropped");

  TEST_ASSERT_EQUAL_size_t(1, host_log_count());
  TEST_ASSERT_LOGGED(TAG, "kept");
  TEST_ASSERT_NOT_LOGGED(NULL, "dropped");
}

void test_log_level_of_one_tag_filters_that_tag_only(void) {
  esp_log_level_set("quiet", ESP_LOG_ERROR);

  ESP_LOGW("quiet", "hidden");
  ESP_LOGE("quiet", "shown");
  ESP_LOGW(TAG, "other tag");

  TEST_ASSERT_NOT_LOGGED("quiet", "hidden");
  TEST_ASSERT_LOGGED("quiet", "shown");
  TEST_ASSERT_LOGGED(TAG, "other tag");
  TEST_ASSERT_EQUAL(ESP_LOG_ERROR, esp_log_level_get("quiet"));
}

void test_log_level_star_sets_every_tag_and_forgets_tag_levels(void) {
  esp_log_level_set("loud", ESP_LOG_INFO);

  esp_log_level_set("*", ESP_LOG_NONE);
  ESP_LOGE("loud", "gone");

  TEST_ASSERT_EQUAL_size_t(0, host_log_count());
  TEST_ASSERT_EQUAL(ESP_LOG_NONE, esp_log_level_get("loud"));
}

void test_log_levels_are_back_to_default_in_the_next_test(void) {
  /* runs after test_log_level_star_sets_every_tag_and_forgets_tag_levels */
  TEST_ASSERT_EQUAL(ESP_LOG_INFO, esp_log_level_get("loud"));
}

void test_log_count_level_counts_each_level(void) {
  ESP_LOGE(TAG, "e1");
  ESP_LOGE(TAG, "e2");
  ESP_LOGW(TAG, "w1");

  TEST_ASSERT_LOG_COUNT(2, ESP_LOG_ERROR);
  TEST_ASSERT_LOG_COUNT(1, ESP_LOG_WARN);
  TEST_ASSERT_LOG_COUNT(0, ESP_LOG_INFO);
}

void test_log_lines_past_the_limit_are_counted_as_dropped(void) {
  for (int i = 0; i < HOST_LOG_LINES + 3; i++) {
    ESP_LOGI(TAG, "line %d", i);
  }

  TEST_ASSERT_EQUAL_size_t(HOST_LOG_LINES, host_log_count());
  TEST_ASSERT_EQUAL_size_t(3, host_log_dropped());
  TEST_ASSERT_EQUAL_STRING("line 0", host_log_at(0)->text);
  TEST_ASSERT_NULL(host_log_at(HOST_LOG_LINES));
}

static char s_hooked[160];
static int s_hook_calls;

static int hook(const char* format, va_list args) {
  s_hook_calls++;
  return vsnprintf(s_hooked, sizeof s_hooked, format, args);
}

void test_log_hook_gets_the_whole_line_as_the_board_prints_it(void) {
  s_hook_calls = 0;
  host_ms(25);
  const uint32_t ms = esp_log_timestamp();
  const vprintf_like_t before = esp_log_set_vprintf(hook);

  ESP_LOGE(TAG, "code %d", 7);

  esp_log_set_vprintf(before);
  char expected[64];
  snprintf(expected, sizeof expected, "E (%lu) unit: code 7\n", (unsigned long)ms);
  TEST_ASSERT_EQUAL_INT(1, s_hook_calls);
  TEST_ASSERT_EQUAL_STRING(expected, s_hooked);
}

void test_log_hex_dump_writes_16_bytes_per_line(void) {
  uint8_t bytes[18];
  for (int i = 0; i < 18; i++) {
    bytes[i] = (uint8_t)i;
  }

  ESP_LOG_BUFFER_HEX(TAG, bytes, sizeof bytes);

  TEST_ASSERT_EQUAL_size_t(2, host_log_count());
  TEST_ASSERT_EQUAL_STRING("00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f", host_log_at(0)->text);
  TEST_ASSERT_EQUAL_STRING("10 11", host_log_at(1)->text);
}

void test_log_is_empty_at_the_start_of_every_test(void) {
  TEST_ASSERT_EQUAL_size_t(0, host_log_count());
  TEST_ASSERT_EQUAL_size_t(0, host_log_dropped());
}
