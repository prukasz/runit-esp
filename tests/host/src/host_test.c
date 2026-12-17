/**
 * @file host_test.c
 * @brief The harness's test-wide parts (host_test.h): failing a test from anywhere, and what runs around every test.
 */
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unity.h"

#include "host_internal.h"
#include "host_test.h"

#define HOST_FAIL_LEN 512 /**< bytes of a failure message kept, with its end */

static char s_message[HOST_FAIL_LEN];
static bool s_expecting;     /* inside HOST_EXPECT_FAIL */
static bool s_caught;        /* HOST_EXPECT_FAIL's statement failed */
static jmp_buf s_expect_point;

jmp_buf* host_expect_fail_point(void) {
  return &s_expect_point;
}

void host_expect_fail_begin(void) {
  s_expecting = true;
  s_caught = false;
}

const char* host_expect_fail_end(void) {
  s_expecting = false;
  return s_caught ? s_message : NULL;
}

/** @brief host_fail and host_fail_at: the failure, its message made already, reported at `line`. */
static void __attribute__((__noreturn__)) fail_at(unsigned line, const char* message) {
  if (s_expecting && !host_in_task()) {
    s_expecting = false;
    s_caught = true;
    snprintf(s_message, sizeof s_message, "%s", message);
    longjmp(s_expect_point, 1);
  }
  snprintf(s_message, sizeof s_message, "%s", message); /* Unity keeps the pointer until it prints */
  if (host_in_task()) {
    /* Unity's jump out of the test belongs to the test's thread: a task's thread cannot take it. */
    fflush(stdout);
    printf("%s:%u:%s:FAIL: %s (in a task)\n", Unity.TestFile != NULL ? Unity.TestFile : "?",
           (unsigned)Unity.CurrentTestLineNumber, Unity.CurrentTestName != NULL ? Unity.CurrentTestName : "?",
           s_message);
    fflush(stdout);
    _Exit(1);
  }
  UnityFail(s_message, line);
  __builtin_unreachable();
}

void host_fail(const char* format, ...) {
  char message[HOST_FAIL_LEN];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof message, format, args);
  va_end(args);
  fail_at((unsigned)Unity.CurrentTestLineNumber, message);
}

void host_fail_at(unsigned line, const char* format, ...) {
  char message[HOST_FAIL_LEN];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof message, format, args);
  va_end(args);
  fail_at(line, message);
}

void host_assert_failed(const char* expr, const char* file, int line) {
  host_fail("configASSERT(%s) failed at %s:%d", expr, file, line);
}

void host_c_assert_failed(const char* expr, const char* file, int line) {
  host_fail("assert(%s) failed at %s:%d", expr, file, line);
}

void host_abort(const char* file, int line) {
  host_fail("abort() called at %s:%d", file, line);
}

void host_reset(void) {
  s_expecting = false;
  host_log_reset();
  host_heap_reset();
  host_platform_reset();
  host_freertos_reset();
}

void host_verify(void) {
  /* A test that failed already may have left a critical section held where it stopped: clear it, say nothing. */
  host_freertos_verify(Unity.CurrentTestFailed == 0);
}
