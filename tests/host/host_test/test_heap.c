/**
 * @file test_heap.c
 * @brief The heap with capabilities (src/host_heap.c): pools, counting in whole words, faults and leak checks.
 */
#include <stdint.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_system.h"
#include "sdkconfig.h"

#include "host_test.h"

void test_heap_counts_a_block_in_whole_words(void) {
  const size_t before = host_heap_in_use(MALLOC_CAP_INTERNAL);
  const size_t blocks = host_heap_blocks();

  void* p = heap_caps_malloc(10, MALLOC_CAP_INTERNAL);

  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_size_t(before + 12, host_heap_in_use(MALLOC_CAP_INTERNAL));
  TEST_ASSERT_EQUAL_size_t(blocks + 1, host_heap_blocks());
  heap_caps_free(p);
  TEST_ASSERT_EQUAL_size_t(before, host_heap_in_use(MALLOC_CAP_INTERNAL));
}

void test_heap_free_size_drops_by_what_is_allocated(void) {
  const size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);

  void* p = heap_caps_malloc(100, MALLOC_CAP_INTERNAL);

  TEST_ASSERT_EQUAL_size_t(before - 100, heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  TEST_ASSERT_LESS_OR_EQUAL_size_t(before - 100, heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  heap_caps_free(p);
}

void test_heap_spiram_block_is_counted_in_spiram_only(void) {
#if CONFIG_SPIRAM
  const size_t internal = host_heap_in_use(MALLOC_CAP_INTERNAL);
  const size_t spiram = host_heap_in_use(MALLOC_CAP_SPIRAM);

  void* p = heap_caps_malloc(1000, MALLOC_CAP_SPIRAM);

  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_size_t(spiram + 1000, host_heap_in_use(MALLOC_CAP_SPIRAM));
  TEST_ASSERT_EQUAL_size_t(internal, host_heap_in_use(MALLOC_CAP_INTERNAL));
  heap_caps_free(p);
#else
  TEST_ASSERT_NULL(heap_caps_malloc(1000, MALLOC_CAP_SPIRAM));
#endif
}

void test_heap_caps_no_pool_has_give_null(void) {
  TEST_ASSERT_NULL(heap_caps_malloc(16, MALLOC_CAP_INTERNAL | MALLOC_CAP_SPIRAM));
}

void test_heap_fail_after_lets_n_succeed_then_fails_every_one(void) {
  host_heap_fail_after(1);

  void* ok = heap_caps_malloc(8, MALLOC_CAP_DEFAULT);
  void* failed = heap_caps_malloc(8, MALLOC_CAP_DEFAULT);
  void* failed_too = heap_caps_calloc(1, 8, MALLOC_CAP_DEFAULT);

  TEST_ASSERT_NOT_NULL(ok);
  TEST_ASSERT_NULL(failed);
  TEST_ASSERT_NULL(failed_too);
  heap_caps_free(ok);
}

void test_heap_limit_is_a_budget_from_now_on(void) {
  host_heap_limit(64);

  void* a = heap_caps_malloc(40, MALLOC_CAP_INTERNAL);
  void* b = heap_caps_malloc(40, MALLOC_CAP_INTERNAL); /* 40 + 40 > 64 */
  void* c = heap_caps_malloc(24, MALLOC_CAP_INTERNAL); /* 40 + 24 = 64 */

  TEST_ASSERT_NOT_NULL(a);
  TEST_ASSERT_NULL(b);
  TEST_ASSERT_NOT_NULL(c);
  TEST_ASSERT_EQUAL_size_t(0, heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  heap_caps_free(a);
  TEST_ASSERT_EQUAL_size_t(40, heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  heap_caps_free(c);
}

void test_heap_reset_lifts_the_limit_between_tests(void) {
  host_heap_limit(64);
  host_heap_fail_after(0);

  host_reset(); /* what runs before every test */

  void* p = heap_caps_malloc(1024, MALLOC_CAP_INTERNAL);

  TEST_ASSERT_NOT_NULL(p);
  heap_caps_free(p);
}

void test_heap_calloc_zeroes_and_realloc_keeps_the_bytes(void) {
  uint8_t* p = heap_caps_calloc(4, 4, MALLOC_CAP_DEFAULT);
  static const uint8_t zero[16] = {0};
  TEST_ASSERT_EQUAL_MEMORY(zero, p, 16);
  memcpy(p, "0123456789abcdef", 16);

  uint8_t* q = heap_caps_realloc(p, 32, MALLOC_CAP_DEFAULT);

  TEST_ASSERT_NOT_NULL(q);
  TEST_ASSERT_EQUAL_MEMORY("0123456789abcdef", q, 16);
  heap_caps_free(q);
}

void test_heap_aligned_alloc_is_aligned(void) {
  void* p = heap_caps_aligned_alloc(64, 100, MALLOC_CAP_DMA);

  TEST_ASSERT_NOT_NULL(p);
  TEST_ASSERT_EQUAL_UINT(0, (uintptr_t)p % 64);
  heap_caps_aligned_free(p);
}

void test_heap_free_heap_size_drops_by_a_default_block(void) {
  const uint32_t heap = esp_get_free_heap_size();
  const uint32_t internal = esp_get_free_internal_heap_size();

  void* p = heap_caps_malloc(100, MALLOC_CAP_DEFAULT); /* the default pool is the internal one */

  TEST_ASSERT_EQUAL_UINT32(heap - 100, esp_get_free_heap_size());
  TEST_ASSERT_EQUAL_UINT32(internal - 100, esp_get_free_internal_heap_size());
  heap_caps_free(p);
  TEST_ASSERT_EQUAL_UINT32(heap, esp_get_free_heap_size());
}

void test_heap_no_leak_fails_on_a_block_left_in_use(void) {
  void* volatile p = NULL; /* set inside HOST_EXPECT_FAIL, which jumps out */

  HOST_EXPECT_FAIL("heap leaked: ", TEST_ASSERT_NO_LEAK(p = heap_caps_malloc(32, MALLOC_CAP_DEFAULT)));

  heap_caps_free(p);
}

void test_heap_no_leak_sees_a_balanced_statement(void) {
  TEST_ASSERT_NO_LEAK({
    void* p = heap_caps_malloc(32, MALLOC_CAP_DEFAULT);
    heap_caps_free(p);
  });
}
