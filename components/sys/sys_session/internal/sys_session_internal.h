/**
 * @file sys_session_internal.h
 * @brief Internal interface between sys_session.c and router/. Not on the component's public include path.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "kconfig/sys_session.h"
#include "sys_session.h"
#include "sys_session_router.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Copies every used session slot out as sys_session_info_t, for the PEERS query of the router.
 * @param[out] out Receives one entry per used slot
 * @return How many entries were written
 */
uint8_t sys_session_list(sys_session_info_t out[CONFIG_SYS_SESSION_MAX]);

#ifdef __cplusplus
}
#endif
