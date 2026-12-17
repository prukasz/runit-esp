/**
 * @file test_platform.c
 * @brief The other ESP-IDF stand-ins (src/host_platform.c): error names and checks, random numbers, restart, the
 *        reset reason and esp_timer.
 */
#include <stdint.h>
#include <string.h>

#include "esp_err.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "host_test.h"

/* ---- errors ----------------------------------------------------------------------------------------------------- */

void test_err_to_name_names_known_codes_and_not_others(void) {
  TEST_ASSERT_EQUAL_STRING("ESP_OK", esp_err_to_name(ESP_OK));
  TEST_ASSERT_EQUAL_STRING("ESP_ERR_TIMEOUT", esp_err_to_name(0x107));
  TEST_ASSERT_EQUAL_STRING("UNKNOWN ERROR", esp_err_to_name(0x7FFF));
}

void test_error_check_without_abort_gives_the_code(void) {
  const esp_err_t rc = ESP_ERROR_CHECK_WITHOUT_ABORT(ESP_ERR_INVALID_ARG);

  TEST_ASSERT_EQUAL_HEX(ESP_ERR_INVALID_ARG, rc);
}

void test_error_check_passes_on_ok(void) {
  ESP_ERROR_CHECK(ESP_OK);
}

/* ---- random numbers --------------------------------------------------------------------------------------------- */

void test_random_is_xorshift32_from_the_seed(void) {
  host_random_seed(1);

  /* xorshift32 (13, 17, 5) from 1 */
  TEST_ASSERT_EQUAL_HEX32(0x00042021, esp_random());
  TEST_ASSERT_EQUAL_HEX32(0x04080601, esp_random());
}

void test_random_gives_pushed_values_first_then_the_sequence(void) {
  host_random_seed(1);
  host_random_push(0xDEADBEEF);
  host_random_push(7);

  TEST_ASSERT_EQUAL_HEX32(0xDEADBEEF, esp_random());
  TEST_ASSERT_EQUAL_HEX32(7, esp_random());
  TEST_ASSERT_EQUAL_HEX32(0x00042021, esp_random());
}

void test_fill_random_writes_words_lowest_byte_first(void) {
  host_random_push(0x04030201);
  host_random_push(0x08070605);
  uint8_t buf[6] = {0};

  esp_fill_random(buf, sizeof buf);

  static const uint8_t expected[6] = {1, 2, 3, 4, 5, 6};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, 6);
}

/* xorshift32 (13, 17, 5) from the default seed 0x2545F491. _a draws two values, so _b, which runs after it, sees the
 * first one again only if the sequence starts again in every test. Each passes alone too. */
void test_random_sequence_starts_again_in_every_test_a(void) {
  TEST_ASSERT_EQUAL_HEX32(0xE124B63A, esp_random());
  TEST_ASSERT_EQUAL_HEX32(0x8B9A74AB, esp_random());
}

void test_random_sequence_starts_again_in_every_test_b(void) {
  TEST_ASSERT_EQUAL_HEX32(0xE124B63A, esp_random());
}

/* ---- restart and reset reason ----------------------------------------------------------------------------------- */

static int s_after_restart;

static void restart_now(void) {
  esp_restart();
}

void test_restart_ends_the_statement_and_is_counted(void) {
  s_after_restart = 0;

  HOST_EXPECT_RESTART(restart_now(); s_after_restart = 1);

  TEST_ASSERT_EQUAL_INT(0, s_after_restart);
  TEST_ASSERT_EQUAL_UINT32(1, host_restart_count());
}

static void restart_task(void* arg) {
  (void)arg;
  esp_restart();
}

void test_restart_from_a_task_is_caught_by_expect_restart(void) {
  TaskHandle_t h = NULL;
  TEST_ASSERT_EQUAL(pdPASS, xTaskCreate(restart_task, "rst", 4096, NULL, 5, &h));

  HOST_EXPECT_RESTART(host_idle());

  TEST_ASSERT_EQUAL_UINT32(1, host_restart_count());
  TEST_ASSERT_TRUE(host_task_ended(h));
}

void test_reset_reason_is_power_on_unless_set(void) {
  TEST_ASSERT_EQUAL(ESP_RST_POWERON, esp_reset_reason());

  host_reset_reason_set(ESP_RST_BROWNOUT);

  TEST_ASSERT_EQUAL(ESP_RST_BROWNOUT, esp_reset_reason());
}

void test_reset_reason_and_restarts_are_back_in_the_next_test(void) {
  host_reset_reason_set(ESP_RST_BROWNOUT);
  HOST_EXPECT_RESTART(esp_restart());

  host_reset(); /* what runs before every test */

  TEST_ASSERT_EQUAL(ESP_RST_POWERON, esp_reset_reason());
  TEST_ASSERT_EQUAL_UINT32(0, host_restart_count());
}

/* ---- esp_timer -------------------------------------------------------------------------------------------------- */

static int s_fired;

static void count(void* arg) {
  (*(int*)arg)++;
}

static esp_timer_handle_t make_timer(void) {
  s_fired = 0;
  const esp_timer_create_args_t args = {.callback = count, .arg = &s_fired, .name = "count"};
  esp_timer_handle_t timer = NULL;
  TEST_ASSERT_EQUAL(ESP_OK, esp_timer_create(&args, &timer));
  return timer;
}

void test_esp_timer_once_fires_once_when_its_time_comes(void) {
  esp_timer_handle_t timer = make_timer();
  TEST_ASSERT_EQUAL(ESP_OK, esp_timer_start_once(timer, 5000));

  host_ms(4);
  TEST_ASSERT_EQUAL_INT(0, s_fired);
  host_ms(1);
  TEST_ASSERT_EQUAL_INT(1, s_fired);
  host_ms(20);

  TEST_ASSERT_EQUAL_INT(1, s_fired);
  TEST_ASSERT_FALSE(esp_timer_is_active(timer));
  TEST_ASSERT_EQUAL(ESP_OK, esp_timer_delete(timer));
}

void test_esp_timer_periodic_fires_every_period(void) {
  esp_timer_handle_t timer = make_timer();
  TEST_ASSERT_EQUAL(ESP_OK, esp_timer_start_periodic(timer, 10000));

  host_ms(35);

  TEST_ASSERT_EQUAL_INT(3, s_fired);
  TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, esp_timer_start_once(timer, 1000)); /* runs already */
  TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, esp_timer_delete(timer));
  TEST_ASSERT_EQUAL(ESP_OK, esp_timer_stop(timer));
  TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, esp_timer_stop(timer));
  TEST_ASSERT_EQUAL(ESP_OK, esp_timer_delete(timer));
}

void test_esp_timer_create_without_callback_is_invalid(void) {
  const esp_timer_create_args_t args = {.name = "none"};
  esp_timer_handle_t timer = NULL;

  TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, esp_timer_create(&args, &timer));
  TEST_ASSERT_NULL(timer);
}

void test_esp_timer_create_reports_no_memory(void) {
  host_heap_fail_after(0);
  const esp_timer_create_args_t args = {.callback = count, .arg = &s_fired};
  esp_timer_handle_t timer = NULL;

  TEST_ASSERT_EQUAL(ESP_ERR_NO_MEM, esp_timer_create(&args, &timer));
}

void test_esp_timer_time_is_the_tick_count_in_us(void) {
  const int64_t start = esp_timer_get_time();

  host_ms(3);

  TEST_ASSERT_EQUAL_INT64(start + 3000, esp_timer_get_time());
}

void test_esp_timer_create_and_delete_leave_the_heap_as_found(void) {
  TEST_ASSERT_NO_LEAK({
    esp_timer_handle_t timer = make_timer();
    esp_timer_delete(timer);
  });
}
