/**
 * @file fake_clock.c
 * @brief The wall clock and the ROM's busy-wait of the time suite (sys/time.h, esp_rom_sys.h): a settable timeval and
 *        counters, so board_time.c can be tested without touching the host's clock.
 */
#include <string.h>
#include <sys/time.h>

#include "esp_rom_sys.h"

static struct timeval s_clock;
static struct timeval s_last_set;
static bool s_fail;
static uint32_t s_sets;
static uint32_t s_delays;
static uint32_t s_last_delay;

int fake_gettimeofday(struct timeval* tv, void* tz) {
  (void)tz;
  *tv = s_clock;
  return 0;
}

int fake_settimeofday(const struct timeval* tv, const void* tz) {
  (void)tz;
  s_sets++;
  s_last_set = *tv;
  if (s_fail) {
    return -1;
  }
  s_clock = *tv;
  return 0;
}

void fake_clock_put(int64_t sec, int64_t usec) {
  s_clock = (struct timeval){.tv_sec = (time_t)sec, .tv_usec = (suseconds_t)usec};
  memset(&s_last_set, 0, sizeof s_last_set);
  s_fail = false;
  s_sets = 0;
  s_delays = 0;
  s_last_delay = 0;
}

void fake_clock_fail(bool fail) {
  s_fail = fail;
}

uint32_t fake_clock_sets(void) {
  return s_sets;
}

struct timeval fake_clock_last_set(void) {
  return s_last_set;
}

void esp_rom_delay_us(uint32_t us) {
  s_delays++;
  s_last_delay = us;
}

uint32_t fake_rom_delays(uint32_t* last_us) {
  *last_us = s_last_delay;
  return s_delays;
}
