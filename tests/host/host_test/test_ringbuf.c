/**
 * @file test_ringbuf.c
 * @brief The no-split ring buffer (src/host_ringbuf.c) against ESP-IDF's layout: an item takes an 8-byte header and its
 *        length rounded up to 4; the largest item is half the buffer, rounded up to 4, less a header.
 */
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"
#include "freertos/task.h"

#include "host_test.h"

#define RB_SIZE 64 /**< every test's buffer: max item 32 - 8 = 24 bytes */

static RingbufHandle_t s_rb;

void setUp(void) {
  s_rb = xRingbufferCreate(RB_SIZE, RINGBUF_TYPE_NOSPLIT);
  TEST_ASSERT_NOT_NULL(s_rb);
}

void tearDown(void) {
  vRingbufferDelete(s_rb);
}

/** @brief Sends `len` bytes of `fill`, without waiting. */
static BaseType_t send_fill(uint8_t fill, size_t len) {
  uint8_t data[32];
  memset(data, fill, sizeof data);
  return xRingbufferSend(s_rb, data, len, 0);
}

/** @brief Receives an item, checks its length and bytes, and returns it. */
static void expect_item(uint8_t fill, size_t len) {
  size_t got = 0;
  uint8_t* item = xRingbufferReceive(s_rb, &got, 0);
  TEST_ASSERT_NOT_NULL(item);
  TEST_ASSERT_EQUAL_size_t(len, got);
  for (size_t i = 0; i < len; i++) {
    TEST_ASSERT_EQUAL_HEX8(fill, item[i]);
  }
  vRingbufferReturnItem(s_rb, item);
}

/** @brief The buffer's pointers, as offsets. */
static void info(UBaseType_t* free_at, UBaseType_t* read_at, UBaseType_t* acquire_at, UBaseType_t* waiting) {
  vRingbufferGetInfo(s_rb, free_at, read_at, NULL, acquire_at, waiting);
}

void test_ringbuf_max_item_is_half_the_buffer_less_a_header(void) {
  TEST_ASSERT_EQUAL_size_t(24, xRingbufferGetMaxItemSize(s_rb));
  TEST_ASSERT_EQUAL_size_t(24, xRingbufferGetCurFreeSize(s_rb));
}

void test_ringbuf_send_refuses_an_item_over_the_max_at_once(void) {
  const TickType_t start = xTaskGetTickCount();

  TEST_ASSERT_EQUAL(pdFALSE, send_fill(0xAA, 25));

  TEST_ASSERT_EQUAL_UINT32(start, xTaskGetTickCount()); /* no wait: it can never fit */
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xAA, 24));
}

void test_ringbuf_item_comes_back_whole_and_in_order(void) {
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0x11, 5));
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0x22, 1));

  expect_item(0x11, 5);
  expect_item(0x22, 1);

  size_t len = 0;
  TEST_ASSERT_NULL(xRingbufferReceive(s_rb, &len, 0));
}

void test_ringbuf_three_items_of_20_bytes_fill_64_bytes(void) {
  /* 12 bytes + 8 of header = 20 each: after 60 the 4 left cannot hold a header, so the buffer is full */
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xA1, 12));
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xB2, 12));
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xC3, 12));

  TEST_ASSERT_EQUAL_size_t(0, xRingbufferGetCurFreeSize(s_rb));
  TEST_ASSERT_EQUAL(pdFALSE, send_fill(0xD4, 1));

  expect_item(0xA1, 12);
  TEST_ASSERT_EQUAL_size_t(12, xRingbufferGetCurFreeSize(s_rb)); /* the 20 bytes freed at the start, less a header */
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xD4, 12));                /* wraps to the start */

  expect_item(0xB2, 12);
  expect_item(0xC3, 12);
  expect_item(0xD4, 12);
}

void test_ringbuf_item_that_does_not_fit_before_the_end_leaves_a_dummy_and_wraps(void) {
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xA1, 20)); /* 0..28 */
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xB2, 20)); /* 28..56 */
  expect_item(0xA1, 20);                          /* frees 0..28 */

  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xC3, 4)); /* 12 bytes: not in the 8 left at 56, so it goes to 0 */

  UBaseType_t free_at, read_at, acquire_at, waiting;
  info(&free_at, &read_at, &acquire_at, &waiting);
  TEST_ASSERT_EQUAL_UINT32(12, acquire_at);
  TEST_ASSERT_EQUAL_UINT32(28, read_at);
  TEST_ASSERT_EQUAL_UINT32(2, waiting);

  expect_item(0xB2, 20);
  expect_item(0xC3, 4); /* the reader skips the dummy at 56 */

  info(&free_at, &read_at, &acquire_at, &waiting);
  TEST_ASSERT_EQUAL_UINT32(12, free_at);
  TEST_ASSERT_EQUAL_UINT32(12, read_at);
  TEST_ASSERT_EQUAL_UINT32(0, waiting);
  TEST_ASSERT_EQUAL_size_t(24, xRingbufferGetCurFreeSize(s_rb));
}

void test_ringbuf_acquired_items_are_received_in_acquire_order_once_completed(void) {
  void* first = NULL;
  void* second = NULL;
  TEST_ASSERT_EQUAL(pdTRUE, xRingbufferSendAcquire(s_rb, &first, 4, 0));
  TEST_ASSERT_EQUAL(pdTRUE, xRingbufferSendAcquire(s_rb, &second, 4, 0));
  memset(first, 0x01, 4);
  memset(second, 0x02, 4);

  TEST_ASSERT_EQUAL(pdTRUE, xRingbufferSendComplete(s_rb, second));
  size_t len = 0;
  TEST_ASSERT_NULL(xRingbufferReceive(s_rb, &len, 0)); /* the first is not complete yet */

  TEST_ASSERT_EQUAL(pdTRUE, xRingbufferSendComplete(s_rb, first));
  expect_item(0x01, 4);
  expect_item(0x02, 4);
}

void test_ringbuf_items_returned_out_of_order_free_space_only_in_order(void) {
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xA1, 12));
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xB2, 12));
  size_t len = 0;
  void* a = xRingbufferReceive(s_rb, &len, 0);
  void* b = xRingbufferReceive(s_rb, &len, 0);

  vRingbufferReturnItem(s_rb, b);
  UBaseType_t free_at;
  info(&free_at, NULL, NULL, NULL);
  TEST_ASSERT_EQUAL_UINT32(0, free_at); /* a still holds the start */

  vRingbufferReturnItem(s_rb, a);
  info(&free_at, NULL, NULL, NULL);
  TEST_ASSERT_EQUAL_UINT32(40, free_at);
}

void test_ringbuf_reset_refuses_while_an_item_is_out(void) {
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xA1, 4));
  size_t len = 0;
  void* item = xRingbufferReceive(s_rb, &len, 0);

  TEST_ASSERT_EQUAL(ESP_ERR_INVALID_STATE, vRingbufferReset(s_rb));

  vRingbufferReturnItem(s_rb, item);
  TEST_ASSERT_EQUAL(ESP_OK, vRingbufferReset(s_rb));
}

static uint8_t s_task_got;

static void receive_task(void* arg) {
  size_t len = 0;
  uint8_t* item = xRingbufferReceive(s_rb, &len, portMAX_DELAY);
  s_task_got = item[0];
  vRingbufferReturnItem(s_rb, item);
  vTaskDelete(NULL);
}

void test_ringbuf_receive_in_task_waits_until_an_item_is_sent(void) {
  s_task_got = 0;
  TaskHandle_t task = NULL;
  xTaskCreate(receive_task, "rb_rx", 4096, NULL, 5, &task);
  host_ms(50);
  TEST_ASSERT_FALSE(host_task_ended(task));

  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0x5A, 3));
  host_idle();

  TEST_ASSERT_TRUE(host_task_ended(task));
  TEST_ASSERT_EQUAL_HEX8(0x5A, s_task_got);
}

void test_ringbuf_send_in_test_times_out_while_full(void) {
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xA1, 24));
  TEST_ASSERT_EQUAL(pdTRUE, send_fill(0xB2, 24)); /* 2 x 32 = 64: full */
  const TickType_t start = xTaskGetTickCount();

  TEST_ASSERT_EQUAL(pdFALSE, send_fill(0xC3, 1));
  TEST_ASSERT_EQUAL(pdFALSE, xRingbufferSend(s_rb, "x", 1, 6));

  TEST_ASSERT_EQUAL_UINT32(start + 6, xTaskGetTickCount());
}

void test_ringbuf_create_no_split_sizes_for_n_items(void) {
  RingbufHandle_t rb = xRingbufferCreateNoSplit(10, 4); /* (12 + 8) x 4 = 80 bytes */

  TEST_ASSERT_EQUAL_size_t(32, xRingbufferGetMaxItemSize(rb));
  vRingbufferDelete(rb);
}

void test_ringbuf_static_buffer_uses_the_callers_memory(void) {
  static uint8_t storage[32] __attribute__((aligned(4)));
  static StaticRingbuffer_t control;
  const size_t blocks = host_heap_blocks();

  RingbufHandle_t rb = xRingbufferCreateStatic(sizeof storage, RINGBUF_TYPE_NOSPLIT, storage, &control);
  TEST_ASSERT_EQUAL(pdTRUE, xRingbufferSend(rb, "abcd", 4, 0));

  TEST_ASSERT_EQUAL_size_t(blocks, host_heap_blocks());
  TEST_ASSERT_EQUAL_MEMORY("abcd", &storage[8], 4); /* after the item's header */
  vRingbufferDelete(rb);
}

void test_ringbuf_create_and_delete_leave_the_heap_as_found(void) {
  TEST_ASSERT_NO_LEAK({
    RingbufHandle_t rb = xRingbufferCreate(128, RINGBUF_TYPE_NOSPLIT);
    vRingbufferDelete(rb);
  });
}
