/**
 * @file host_assert.h
 * @brief Unity assertions on what the stand-ins saw: log lines and heap leaks.
 */
#pragma once

#include <stdio.h>

#include "unity.h"

#include "host_log.h"
#include "host_platform.h"

/** @brief A line with this tag (any, when NULL) and containing `needle` was logged. */
#define TEST_ASSERT_LOGGED(tag, needle)                                                       \
  do {                                                                                        \
    if (host_log_find((tag), (needle)) == NULL) {                                             \
      char msg_[160];                                                                         \
      snprintf(msg_, sizeof msg_, "no log line with \"%s\"", (needle));                       \
      TEST_FAIL_MESSAGE(msg_);                                                                \
    }                                                                                         \
  } while (0)

/** @brief No line with this tag (any, when NULL) and containing `needle` was logged. */
#define TEST_ASSERT_NOT_LOGGED(tag, needle)                                                   \
  do {                                                                                        \
    const host_log_line_t* line_ = host_log_find((tag), (needle));                            \
    if (line_ != NULL) {                                                                      \
      char msg_[HOST_LOG_TEXT_LEN + 32];                                                      \
      snprintf(msg_, sizeof msg_, "unexpected log line \"%s\"", line_->text);                 \
      TEST_FAIL_MESSAGE(msg_);                                                                \
    }                                                                                         \
  } while (0)

/** @brief Exactly `count` lines at `level` were logged. */
#define TEST_ASSERT_LOG_COUNT(count, level) \
  TEST_ASSERT_EQUAL_size_t_MESSAGE((count), host_log_count_level(level), "log lines at this level")

/**
 * @brief Runs a statement and checks that it leaves the heap as it found it: as many blocks and bytes in use.
 */
#define TEST_ASSERT_NO_LEAK(...)                                                              \
  do {                                                                                        \
    const size_t blocks_ = host_heap_blocks();                                                \
    const size_t bytes_ = host_heap_in_use(0);                                                \
    __VA_ARGS__;                                                                              \
    TEST_ASSERT_EQUAL_size_t_MESSAGE(blocks_, host_heap_blocks(), "heap blocks leaked");      \
    TEST_ASSERT_EQUAL_size_t_MESSAGE(bytes_, host_heap_in_use(0), "heap bytes leaked");       \
  } while (0)
