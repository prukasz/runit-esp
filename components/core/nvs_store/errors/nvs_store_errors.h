/**
 * @file nvs_store_errors.h
 * @brief The errors of the store (module MODULE_ID_NVS).
 */

#pragma once

#include "errors.h"
#include "nvs_store_id.h"

/** @brief The store's error table as an X-macro map: rows X(M, name, code, severity, fields). */
#define ERR_NVS_STORE_MAP(X, M)                                                                                       \
  X(M, ERR_NVS_NO_CHUNK,  1, ERR_SEV_LOW,    { uint16_t chunk; })                                                       \
  X(M, ERR_NVS_NOT_FOUND, 2, ERR_SEV_LOW,    {}) /* get, erase: no such key */                                         \
  X(M, ERR_NVS_ERASED,    3, ERR_SEV_MEDIUM, { uint32_t code; }) /* init: unusable partition erased, ready empty */

ERR_TAGS_DECLARE(MODULE_ID_NVS, ERR_NVS_STORE_MAP)
