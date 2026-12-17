/**
 * @file time.h
 * @brief The C library's sys/time.h, with the wall clock of the time suite: gettimeofday and settimeofday read and set
 *        fake_clock.c's clock, never the host's.
 */
#pragma once

#include_next <sys/time.h>

#include <stdbool.h>
#include <stdint.h>

#if defined(_WIN32) && !defined(_SUSECONDS_T_DEFINED)
typedef long suseconds_t; /* MinGW's timeval has a long tv_usec and no suseconds_t; ESP-IDF's newlib has one */
#endif

/** @brief The clock's gettimeofday: the time fake_clock_put put. */
int fake_gettimeofday(struct timeval* tv, void* tz);
/** @brief The clock's settimeofday: sets the time, or fails as fake_clock_fail says. */
int fake_settimeofday(const struct timeval* tv, const void* tz);

#define gettimeofday fake_gettimeofday
#define settimeofday fake_settimeofday

/** @brief Puts the clock at `sec` seconds and `usec` microseconds. */
void fake_clock_put(int64_t sec, int64_t usec);
/** @brief Makes every settimeofday fail (true) or work (false). */
void fake_clock_fail(bool fail);
/** @brief How many times settimeofday was called since fake_clock_put. */
uint32_t fake_clock_sets(void);
/** @brief What the last settimeofday was given. */
struct timeval fake_clock_last_set(void);
