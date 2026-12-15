/**
 * @file sys_watch_errors.h
 * @brief Error definitions of the watch service (MODULE_ID_WATCH).
 */

#pragma once

#include "errors.h"
#include "sys_watch_id.h"

/**
 * @brief Error map of sys_watch: every tag except NO_VALUE and STALE carries the watch's id.
 * @param X Called once per row with (M, tag, ID, severity, payload).
 * @param M The map's first argument, passed through to X.
 */
#define ERR_SYS_WATCH_MAP(X, M)                                                                                         \
  X(M, ERR_WATCH_NOT_FOUND, 1, ERR_SEV_MEDIUM, { uint8_t id; })                                                         \
  X(M, ERR_WATCH_NOT_READ,  2, ERR_SEV_MEDIUM, { uint8_t id; }) /* ADD/read: request is no read */                      \
  X(M, ERR_WATCH_NO_VALUE,  3, ERR_SEV_LOW,    { uint8_t board; }) /* cached read: no valid copy yet */                 \
  X(M, ERR_WATCH_STALE,     4, ERR_SEV_MEDIUM, { uint8_t board; uint16_t age_ms; }) /* cached read: copy too old */

ERR_TAGS_DECLARE(MODULE_ID_WATCH, ERR_SYS_WATCH_MAP)
