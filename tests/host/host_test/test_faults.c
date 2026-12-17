/**
 * @file test_faults.c
 * @brief The mistakes the harness catches in the test's own thread: each one fails the test, as it would crash or
 *        assert on the board, instead of passing by luck.
 */
#include <assert.h>
#include <stdlib.h>

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"
#include "freertos/task.h"

#include "host_test.h"

void test_fault_wait_inside_a_critical_section(void) {
  static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  portENTER_CRITICAL(&mux);

  HOST_EXPECT_FAIL("waits inside a critical section", vTaskDelay(1));

  portEXIT_CRITICAL(&mux);
}

void test_fault_exit_of_a_critical_section_not_held(void) {
  static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

  HOST_EXPECT_FAIL("not held", portEXIT_CRITICAL(&mux));
}

void test_fault_wait_in_an_interrupt_handler(void) {
  host_isr_set(true);

  HOST_EXPECT_FAIL("waits in an interrupt handler", ulTaskNotifyTake(pdTRUE, 10));

  host_isr_set(false);
}

void test_fault_wait_with_no_timeout_that_nothing_ends(void) {
  HOST_EXPECT_FAIL("waits forever", ulTaskNotifyTake(pdTRUE, portMAX_DELAY));
}

void test_fault_failed_config_assert(void) {
  const int zero = 0;

  HOST_EXPECT_FAIL("configASSERT(zero == 1)", configASSERT(zero == 1));
}

void test_fault_failed_c_assert(void) {
  const int zero = 0;

  HOST_EXPECT_FAIL("assert(zero == 1) failed", assert(zero == 1));
}

void test_fault_abort(void) {
  HOST_EXPECT_FAIL("abort() called at ", abort());
}

void test_fault_failed_esp_error_check(void) {
  HOST_EXPECT_FAIL("ESP_ERR_NO_MEM", ESP_ERROR_CHECK(ESP_ERR_NO_MEM));
}

void test_fault_restart_outside_expect_restart(void) {
  HOST_EXPECT_FAIL("outside HOST_EXPECT_RESTART", esp_restart());
}

void test_fault_free_of_a_block_twice(void) {
  void* p = heap_caps_malloc(8, MALLOC_CAP_DEFAULT);
  heap_caps_free(p);

  HOST_EXPECT_FAIL("not a block in use", heap_caps_free(p));
}

void test_fault_ring_buffer_kind_the_host_does_not_model(void) {
  HOST_EXPECT_FAIL("only RINGBUF_TYPE_NOSPLIT", xRingbufferCreate(64, RINGBUF_TYPE_BYTEBUF));
}

void test_fault_run_of_a_task_that_is_not_alive(void) {
  HOST_EXPECT_FAIL("not a live task", host_task_run(NULL));
}

static TaskHandle_t s_ping;
static TaskHandle_t s_pong;

static void bounce_task(void* arg) {
  TaskHandle_t* other = arg;
  while (true) {
    xTaskNotifyGive(*other);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
  }
}

void test_fault_tasks_that_wake_each_other_forever(void) {
  xTaskCreate(bounce_task, "ping", 4096, &s_pong, 5, &s_ping);
  xTaskCreate(bounce_task, "pong", 4096, &s_ping, 5, &s_pong);

  HOST_EXPECT_FAIL("tasks never settle", host_idle());

  vTaskDelete(s_ping);
  vTaskDelete(s_pong);
}
