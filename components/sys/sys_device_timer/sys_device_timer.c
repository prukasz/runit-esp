/**
 * @file sys_device_timer.c
 * @brief Device-owned timer implementation (sys_device_timer.h): dispatches timer ticks via sys_device_step() and
 * stops the timer automatically on device removal.
 */

#include "sys_device_timer.h"

/* The callback's ctx packs sys_device_target_t ([op u16][gen u8][id u8]) into void*: the timers' task holds
 * nothing of a device that can go away, and the generation tells the owner from a device created later under its ID. */

/**
 * @brief Board-timer expiry callback: unpacks the device target and invokes sys_device_step().
 * @param[in] ctx Packed sys_device_target_t.
 */
static void on_expiry(void* ctx) {
  const sys_device_target_t t = sys_device_target_unpack(ctx);
  err_report(sys_device_step(t.id, t.gen, t.op));
}

/**
 * @brief Device resource cleanup callback: stops the timer before the registry frees the driver struct.
 * @param[in] arg Pointer to sys_device_timer_t.
 * @return NULL.
 */
static err_h release(void* arg) {
  sys_device_timer_t* t = arg;
  board_timer_stop(&t->timer);
  return NULL;
}

err_h sys_device_timer_init(uint8_t owner, sys_device_timer_t* t, uint16_t op) {
  ERR_CHECK((op >> 8) == SYS_DEVICE_CONTRACT_OWN, ERR_BAD_ARG);  // a step is an own op (sys_device_step)
  board_timer_init(&t->timer, on_expiry,
                   sys_device_target_pack((sys_device_target_t){.id = owner, .gen = sys_device_gen(owner), .op = op}));
  return sys_device_res_add(owner, &t->res, release, t);
}
