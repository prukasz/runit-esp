/**
 * @file test_restart.c
 * @brief Delayed RESTART test for sys_system (in its own executable because esp_restart() ends the board_timer task).
 */
#include <string.h>

#include "router.h"
#include "sys_system.h"
#include "sys_system_router.h"

#include "host_freertos.h"
#include "host_test.h"

void test_restart_waits_100ms_before_calling_esp_restart(void) {
  const uint8_t req[] = {MODULE_ID_SYS, CMD_DIR_WRITE, SYS_OP_RESTART};
  uint8_t ans[16];
  cmd_out_t out = {.data = ans, .cap = sizeof ans};

  TEST_ASSERT_NULL(router_route((cmd_in_t){req, sizeof req}, &out));
  host_ms(90);
  TEST_ASSERT_EQUAL_UINT32(0, host_restart_count());

  HOST_EXPECT_RESTART(host_ms(20));
  TEST_ASSERT_EQUAL_UINT32(1, host_restart_count());
}
