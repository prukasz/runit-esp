/**
 * @file errtest.h
 * @brief The test module of the errors suite: tags of every kind (no severity, low, critical, a full payload), and
 *        what every test file of the suite uses to see the pool. errtest.c registers MODULE_ID_ERRTEST once.
 */
#pragma once

#include <stdint.h>

#include "errors.h"
#include "kconfig/errors.h"

/** @brief The test module's number: no firmware module has it. */
enum { MODULE_ID_ERRTEST = 0xF0 };

/** @brief The test module's tags, as a module's map. */
#define ERR_ERRTEST_MAP(X, M)                                                          \
  X(M, ERR_T_CONTEXT, 1, ERR_SEV_NONE,     {})                                         \
  X(M, ERR_T_LOW,     2, ERR_SEV_LOW,      { uint8_t a; })                             \
  X(M, ERR_T_CRIT,    3, ERR_SEV_CRITICAL, { uint16_t b; })                            \
  X(M, ERR_T_FULL,    4, ERR_SEV_MEDIUM,   { uint8_t bytes[ERR_DATA_MAX]; })
ERR_TAGS_DECLARE(MODULE_ID_ERRTEST, ERR_ERRTEST_MAP)

/** @brief A tag of a module no one registered. */
#define ERR_T_UNKNOWN ERR_TAG(0xF1, 7)

/** @brief Forces fake board_time_set() to fail while `fail` is true (defined in fake_board_time.c). */
void fake_board_time_fail_set(bool fail);

/**
 * @brief How many nodes the pool can still give: takes them all until the pool-empty node comes, then frees them.
 * @return The free nodes
 */
static inline uint32_t errtest_free_nodes(void) {
  err_h held[CONFIG_ERRORS_POOL_BLOCKS + 1];
  uint32_t n = 0;
  while (n <= CONFIG_ERRORS_POOL_BLOCKS) {
    err_h e = ERR_NEW(ERR_BAD_ARG);
    if (err_tag(e) == ERR_POOL_EMPTY) {
      break;
    }
    held[n++] = e;
  }
  for (uint32_t i = 0; i < n; i++) {
    err_free(held[i]);
  }
  return n;
}
