/**
 * @file host_log.h
 * @brief The log lines the code under test wrote (esp_log.h, src/host_log.c).
 *
 * Every line that passes the build-time and run-time filters is kept, in order, up to HOST_LOG_LINES lines; later
 * ones are counted as dropped. host_reset forgets them.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_log.h"

#define HOST_LOG_LINES    256 /**< lines kept */
#define HOST_LOG_TAG_LEN  32  /**< bytes of a tag kept, with its end */
#define HOST_LOG_TEXT_LEN 256 /**< bytes of a line's text kept, with its end */

/** @brief One line. */
typedef struct {
  esp_log_level_t level;          /**< its level */
  char tag[HOST_LOG_TAG_LEN];     /**< its tag */
  char text[HOST_LOG_TEXT_LEN];   /**< its text, without level, time, tag or line end */
} host_log_line_t;

/** @brief How many lines are kept. */
size_t host_log_count(void);

/** @brief How many kept lines have `level`. */
size_t host_log_count_level(esp_log_level_t level);

/** @brief How many lines did not fit. */
size_t host_log_dropped(void);

/** @brief The `i`th line, oldest first, or NULL past the last. */
const host_log_line_t* host_log_at(size_t i);

/**
 * @brief The first line whose tag is `tag` (any, when NULL) and whose text contains `needle`.
 * @return The line, or NULL.
 */
const host_log_line_t* host_log_find(const char* tag, const char* needle);

/** @brief Forgets the kept lines. */
void host_log_clear(void);

/** @brief Whether the default vprintf function also prints the lines, to stderr. */
void host_log_echo(bool on);
