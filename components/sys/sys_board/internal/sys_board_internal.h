/**
 * @file sys_board_internal.h
 * @brief Seam between sys_board.c and its router (sys_board_router.c). Not on the component's public include path.
 */

#pragma once

#include "nvs_store.h"

/**
 * @brief Returns the profile's JSON store handle: the app's definition of the board; the firmware never reads it.
 * @return Pointer to the open nvs_store_json_t handle.
 */
nvs_store_json_t* sys_board_json(void);
