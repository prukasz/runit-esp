/**
 * @file timtest.h
 * @brief What the sys_device_timer suite's test files use: the sys_device suite's devtest.h (its spy, error sink,
 *        jobs and the teardown that leaves the registry empty: this suite builds with that suite's support files) and
 *        ttim, a test driver with a timer (ttim.c), and what its ticks saw.
 */
#pragma once

#include "../../sys_device/host_test/devtest.h"
#include "sys_device_timer.h"

/** @brief ttim's type: no firmware type has it. */
#define TTIM_TYPE_ID 0x7F21u

/** @brief ttim's own ops: the timer's TICK, an op that is not a step, and the timer's start and stop. */
#define OWN_TTIM_OPERATIONS(X, P)                                   \
  X(P, OP_TICK,  0x00, cmd_none_t, cmd_none_t, SYS_DEVICE_OP_LOCAL) \
  X(P, OP_OTHER, 0x01, cmd_none_t, cmd_none_t, SYS_DEVICE_OP_LOCAL) \
  X(P, OP_START, 0x02, cmd_none_t, tc_ms_t,    0)                   \
  X(P, OP_STOP,  0x03, cmd_none_t, cmd_none_t, 0)
SYS_DEVICE_OWN_DECLARE(OWN_TTIM)

/** @brief ttim's create struct: the op its timer steps, the period it starts it with (0: not started) and whether
 *         create() then fails. */
typedef struct __attribute__((packed)) {
  uint16_t op;
  uint16_t period;
  uint8_t fail;
} ttim_cfg_t;

/** @brief What a ttim's ticks saw. */
typedef struct {
  uint32_t ticks;             /**< TICKs run */
  uint32_t others;            /**< OTHERs run */
  uint32_t at[8];             /**< The tick count of each TICK */
  uint8_t self;               /**< sys_device_self() in the last */
  uint8_t gen;                /**< sys_device_gen(self) then */
  TaskHandle_t task;          /**< The task it ran on */
  uint32_t stop_after;        /**< The TICK that stops the timer (0: none) */
  bool fail;                  /**< TICK fails with ERR_T_LOW{a = id} */
  int8_t running_at_release;  /**< The timer's `running` when the device's first resource was released (-1: not) */
} ttim_seen_t;

extern ttim_seen_t ttim_seen[SYS_DEVICE_COUNT];

/** @brief Creates ttim `id`. */
static inline err_h create_ttim(uint8_t id, uint16_t op, uint16_t period, uint8_t fail) {
  const ttim_cfg_t cfg = {.op = op, .period = period, .fail = fail};
  return create_raw(id, TTIM_TYPE_ID, 0, &cfg, sizeof cfg);
}

/** @brief Clears what the ttims saw. */
static inline void ttim_reset(void) {
  memset(ttim_seen, 0, sizeof ttim_seen);
  for (uint32_t i = 0; i < SYS_DEVICE_COUNT; i++) {
    ttim_seen[i].running_at_release = -1;
  }
}
