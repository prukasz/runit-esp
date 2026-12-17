/**
 * @file fake_ble_stack.h
 * @brief Controls and spies for fake sys_ble_stack and sys_ble_central in sys_ble host tests.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  int init_calls;
  int add_boot_calls;
  int run_calls;
  int add_calls;
  int delete_calls;
  int terminate_calls;
  int notify_calls;
  int notify_nomem_once;
  int scan_start_calls;
  uint16_t last_scan_ms;
  uint16_t next_handle;
  uint8_t notify_pkts[16][64];
  uint32_t notify_lens[16];
  bool notify_ind[16];
} fake_ble_t;

extern fake_ble_t g_fble;

void fake_ble_reset(void);
