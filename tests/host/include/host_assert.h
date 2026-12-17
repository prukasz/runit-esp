/**
 * @file host_assert.h
 * @brief Unity assertions on what the stand-ins saw: log lines and heap leaks.
 */
#pragma once

#include <stdio.h>

#include "unity.h"

#include "host_log.h"
#include "host_platform.h"
#include "host_test.h"

/**
 * Each fails with host_fail_at at the line it is written on, so HOST_EXPECT_FAIL can check that it fails.
 */

/** @brief A line with this tag (any, when NULL) and containing `needle` was logged. */
#define TEST_ASSERT_LOGGED(tag, needle)                                                       \
  do {                                                                                        \
    if (host_log_find((tag), (needle)) == NULL) {                                             \
      host_fail_at(__LINE__, "no log line with \"%s\"", (needle));                            \
    }                                                                                         \
  } while (0)

/** @brief No line with this tag (any, when NULL) and containing `needle` was logged. */
#define TEST_ASSERT_NOT_LOGGED(tag, needle)                                                   \
  do {                                                                                        \
    const host_log_line_t* line_ = host_log_find((tag), (needle));                            \
    if (line_ != NULL) {                                                                      \
      host_fail_at(__LINE__, "unexpected log line \"%s\"", line_->text);                      \
    }                                                                                         \
  } while (0)

/** @brief Exactly `count` lines at `level` were logged. */
#define TEST_ASSERT_LOG_COUNT(count, level)                                                   \
  do {                                                                                        \
    const size_t want_ = (count);                                                             \
    const size_t got_ = host_log_count_level(level);                                          \
    if (got_ != want_) {                                                                      \
      host_fail_at(__LINE__, "%lu log lines at level %d, expected %lu", (unsigned long)got_, (int)(level),  \
                   (unsigned long)want_);                                                     \
    }                                                                                         \
  } while (0)

/**
 * @brief Runs a statement and checks that it leaves the heap as it found it: as many blocks and bytes in use.
 */
#define TEST_ASSERT_NO_LEAK(...)                                                              \
  do {                                                                                        \
    const size_t blocks_ = host_heap_blocks();                                                \
    const size_t bytes_ = host_heap_in_use(0);                                                \
    __VA_ARGS__;                                                                              \
    if (host_heap_blocks() != blocks_ || host_heap_in_use(0) != bytes_) {                     \
      host_fail_at(__LINE__, "heap leaked: %lu blocks and %lu bytes in use, %lu and %lu before",  \
                   (unsigned long)host_heap_blocks(), (unsigned long)host_heap_in_use(0),     \
                   (unsigned long)blocks_, (unsigned long)bytes_);                            \
    }                                                                                         \
  } while (0)
