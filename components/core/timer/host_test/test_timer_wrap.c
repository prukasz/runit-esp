/**
 * @file test_timer_wrap.c
 * @brief The board's timers across the wrap of the tick count. Its own file: the harness walks the ticks to the wrap
 *        one by one (some seconds), and the other tests need not wait for it.
 */
#include "board_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "host_freertos.h"
#include "host_test.h"

static board_timer_t s_timer;
static uint32_t s_calls;
static TickType_t s_at;

static void count(void* ctx) {
  (void)ctx;
  s_calls++;
  s_at = xTaskGetTickCount();
}

void tearDown(void) {
  board_timer_stop(&s_timer);
}

void test_timer_due_across_the_wrap_of_the_tick_count_runs_on_time(void) {
  board_timer_init(&s_timer, count, NULL);
  host_ticks_pass((uint32_t)(UINT32_MAX - xTaskGetTickCount()) - 4); /* 5 ticks before it wraps to 0 */
  const TickType_t start = xTaskGetTickCount();

  board_timer_start(&s_timer, 10); /* due at 5 after the wrap */

  host_ms(9);
  TEST_ASSERT_EQUAL_UINT32(0, s_calls);
  host_ms(1);
  TEST_ASSERT_EQUAL_UINT32(1, s_calls);
  TEST_ASSERT_EQUAL_UINT32(10, (uint32_t)(s_at - start));
  TEST_ASSERT_EQUAL_UINT32(5, xTaskGetTickCount()); /* it did wrap */
  host_ms(10);
  TEST_ASSERT_EQUAL_UINT32(2, s_calls);
}
