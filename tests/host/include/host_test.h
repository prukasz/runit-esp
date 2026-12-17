/**
 * @file host_test.h
 * @brief What a host test includes: Unity and the harness's controls (tests/host/README.md).
 *
 * run.py makes each test file one executable with a main of its own: it runs every `void test_...(void)` of the file,
 * in order, each between host_reset and host_verify, with the file's setUp and tearDown when it has them.
 */
#pragma once

#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "unity.h"

#include "host_assert.h"
#include "host_freertos.h"
#include "host_log.h"
#include "host_platform.h"

/**
 * @brief Fails the running test with a message, like TEST_FAIL_MESSAGE. Does not return.
 *
 * Called from the test's own code it ends the test, and the next one runs. Called from a task (whose thread cannot
 * jump to the test's) it prints the failure and ends the executable with exit code 1.
 */
void host_fail(const char* format, ...) __attribute__((__noreturn__, format(printf, 1, 2)));

/**
 * @brief host_fail reported at `line` of the test file: the harness's assertions (host_assert.h) fail with it, so a
 *        failed one names its own line and HOST_EXPECT_FAIL can catch it.
 */
void host_fail_at(unsigned line, const char* format, ...) __attribute__((__noreturn__, format(printf, 2, 3)));

/**
 * @brief Puts the harness back as it was before the first test: the log, heap faults, random numbers, restarts and
 *        the interrupt flag. The kernel and the code under test keep their state: a test file is one boot.
 */
void host_reset(void);

/** @brief Checks what a test must leave behind: no critical section held. */
void host_verify(void);

/** @cond */
jmp_buf* host_expect_fail_point(void);
void host_expect_fail_begin(void);
const char* host_expect_fail_end(void);
/** @endcond */

/**
 * @brief Runs a statement that must make the harness fail the test (host_fail: a failed configASSERT or
 *        ESP_ERROR_CHECK, a wait in a critical section, a double free...) with a message containing `needle`. The
 *        failure ends the statement there and the test goes on after the macro; a statement that does not fail, or
 *        fails with another message, fails the test. Only for failures in the test's own thread: one in a task ends
 *        the executable.
 */
#define HOST_EXPECT_FAIL(needle, ...)                                                         \
  do {                                                                                        \
    host_expect_fail_begin();                                                                 \
    if (setjmp(*host_expect_fail_point()) == 0) {                                             \
      __VA_ARGS__;                                                                            \
    }                                                                                         \
    const char* got_ = host_expect_fail_end();                                                \
    if (got_ == NULL) {                                                                       \
      TEST_FAIL_MESSAGE("the statement did not fail the test");                               \
    } else if (strstr(got_, (needle)) == NULL) {                                              \
      char msg_[600];                                                                         \
      snprintf(msg_, sizeof msg_, "failed with \"%s\", not with \"%s\"", got_, (needle));   \
      TEST_FAIL_MESSAGE(msg_);                                                                \
    }                                                                                         \
  } while (0)
