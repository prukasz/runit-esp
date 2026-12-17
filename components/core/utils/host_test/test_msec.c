/**
 * @file test_msec.c
 * @brief MSEC (utils.h): milliseconds to ticks, rounded up, in 64 bits. The board ticks at 1 kHz, where MSEC is the
 *        identity; the rounding shows at a slower tick, so the second half of the file redefines the tick rate (MSEC
 *        reads it where it is used).
 */
#include "utils.h"

#include "host_test.h"

void test_msec_at_1_khz_is_the_milliseconds(void) {
  TEST_ASSERT_EQUAL_UINT32(1000, configTICK_RATE_HZ);
  TEST_ASSERT_EQUAL_UINT32(0, MSEC(0));
  TEST_ASSERT_EQUAL_UINT32(1, MSEC(1));
  TEST_ASSERT_EQUAL_UINT32(1500, MSEC(1500));
}

void test_msec_of_the_most_milliseconds_does_not_overflow_on_the_way(void) {
  TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, MSEC(UINT32_MAX));
  TEST_ASSERT_EQUAL_UINT32(4294968u, MSEC(4294968u)); /* times 1000 is past 32 bits */
}

void test_msec_no_wait_is_0_ticks(void) {
  TEST_ASSERT_EQUAL_UINT32(0, NO_WAIT);
}

#undef configTICK_RATE_HZ
#define configTICK_RATE_HZ ((TickType_t)100)

void test_msec_at_100_hz_rounds_up_to_a_whole_tick(void) {
  TEST_ASSERT_EQUAL_UINT32(0, MSEC(0));
  TEST_ASSERT_EQUAL_UINT32(1, MSEC(1)); /* any time waits a tick */
  TEST_ASSERT_EQUAL_UINT32(1, MSEC(10));
  TEST_ASSERT_EQUAL_UINT32(2, MSEC(11));
  TEST_ASSERT_EQUAL_UINT32(2, MSEC(20));
  TEST_ASSERT_EQUAL_UINT32(429496730u, MSEC(UINT32_MAX)); /* 429496729.5 up */
}
