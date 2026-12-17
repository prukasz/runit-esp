/**
 * @file stdlib.h
 * @brief The C library's stdlib.h, with abort() failing the test (src/host_test.c) instead of ending the executable:
 *        on the board abort() is a panic that restarts it, so code that must abort is run in HOST_EXPECT_FAIL.
 */
#pragma once

#include_next <stdlib.h>

/** @brief Fails the running test where the code called abort(). Does not return. */
void host_abort(const char* file, int line) __attribute__((__noreturn__));
#define abort() host_abort(__FILE__, __LINE__)
