/**
 * @file sys_board.c
 * @brief Board profile storage and boot replay (sys_board.h): opens the board JSON file and queues boot records.
 */

#include "sys_board.h"

#include <string.h>

#include "kconfig/sys_actions.h"
#include "router_queue.h"
#include "sys_actions.h"
#include "sys_actions_router.h"
#include "sys_board_internal.h"
#include "sys_board_router.h"

/** @brief NVS namespace holding the board profile JSON. */
#define JSON_NAMESPACE "board"

/** @brief Handle to the board's stored JSON descriptor. */
static nvs_store_json_t s_json;

err_h sys_board_init(void) {
  return nvs_store_json_open(&s_json, CONFIG_SYS_ACTIONS_PARTITION, JSON_NAMESPACE);
}

nvs_store_json_t* sys_board_json(void) {
  return &s_json;
}

/**
 * @brief Queues a RUN_ALL of stored record `id` on the router if it exists in NVS.
 * @param[in] id Action record ID to replay.
 * @return NULL if queued or not yet stored, or the info/inject error.
 */
static err_h boot_record(uint32_t id) {
  sys_actions_info_t info;
  err_h err = sys_actions_info(id, &info);
  if (err != NULL && err_root_tag(err) == ERR_ACTION_NOT_FOUND) {
    err_free(err);
    return NULL;  // record not stored yet: nothing to replay
  }
  ERR_TRY(err);
  uint8_t req[3 + sizeof(id)] = {MODULE_ID_ACTIONS, CMD_DIR_WRITE, ACTIONS_OP_RUN_ALL};
  memcpy(req + 3, &id, sizeof(id));
  return router_inject((cmd_in_t){req, sizeof(req)}, 0, NULL, NULL);
}

err_h sys_board_boot(void) {
  return boot_record(SYS_ACTIONS_ID_BOARD);
}

err_h sys_board_boot_project(void) {
  ERR_TRY(boot_record(SYS_ACTIONS_ID_WIFI));
  ERR_TRY(boot_record(SYS_ACTIONS_ID_MQTT));
  ERR_TRY(boot_record(SYS_ACTIONS_ID_LINKS));
  return boot_record(SYS_ACTIONS_ID_PROJECT);
}
