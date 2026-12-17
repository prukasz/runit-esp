/**
 * @file esp_log.h
 * @brief ESP-IDF's `esp_log.h` on the host (src/host_log.c).
 *
 * A log call goes where it goes on the board: it is filtered at build time by LOG_LOCAL_LEVEL (default
 * CONFIG_LOG_MAXIMUM_LEVEL) and at run time by the tag's level (esp_log_level_set, default CONFIG_LOG_DEFAULT_LEVEL),
 * then the line "<letter> (<ms>) <tag>: <text>\n" is handed to the vprintf function (esp_log_set_vprintf). On top,
 * every line that passes the filters is kept for the test to read (host_log.h). The default vprintf function writes
 * nothing unless the test asks for it (host_log_echo, or HOST_LOG_ECHO=1 in the environment).
 */
#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include "sdkconfig.h"

/** @brief A log level. */
typedef enum {
  ESP_LOG_NONE    = 0, /**< nothing */
  ESP_LOG_ERROR   = 1, /**< errors */
  ESP_LOG_WARN    = 2, /**< warnings */
  ESP_LOG_INFO    = 3, /**< information */
  ESP_LOG_DEBUG   = 4, /**< debugging */
  ESP_LOG_VERBOSE = 5, /**< everything */
  ESP_LOG_MAX     = 6, /**< the number of levels */
} esp_log_level_t;

/** @brief Where log lines go. */
typedef int (*vprintf_like_t)(const char*, va_list);

#ifndef LOG_LOCAL_LEVEL
#ifdef CONFIG_LOG_MAXIMUM_LEVEL
#define LOG_LOCAL_LEVEL CONFIG_LOG_MAXIMUM_LEVEL
#else
#define LOG_LOCAL_LEVEL ESP_LOG_INFO
#endif
#endif

/**
 * @brief Sets the level of one tag, or of every tag with "*" (which also forgets the levels set per tag).
 */
void esp_log_level_set(const char* tag, esp_log_level_t level);

/** @brief The level of a tag. */
esp_log_level_t esp_log_level_get(const char* tag);

/**
 * @brief Sets where log lines go.
 * @return The function they went to before.
 */
vprintf_like_t esp_log_set_vprintf(vprintf_like_t func);

/** @brief Milliseconds since start, as the log prints them: the kernel's tick count in ms. */
uint32_t esp_log_timestamp(void);

/** @brief esp_log_timestamp before the scheduler runs. */
uint32_t esp_log_early_timestamp(void);

/** @brief Logs a line: what every ESP_LOGx macro calls. */
void esp_log_write(esp_log_level_t level, const char* tag, const char* format, ...)
    __attribute__((format(printf, 3, 4)));

/** @brief esp_log_write with a va_list. */
void esp_log_writev(esp_log_level_t level, const char* tag, const char* format, va_list args);

/** @brief Logs `buff_len` bytes as hex, 16 per line, at `level`. */
void esp_log_buffer_hex_internal(const char* tag, const void* buffer, uint16_t buff_len, esp_log_level_t level);

#define ESP_LOG_LEVEL(level, tag, format, ...) esp_log_write((level), (tag), format, ##__VA_ARGS__)

#define ESP_LOG_LEVEL_LOCAL(level, tag, format, ...)              \
  do {                                                            \
    if (LOG_LOCAL_LEVEL >= (level)) {                             \
      ESP_LOG_LEVEL((level), (tag), format, ##__VA_ARGS__);       \
    }                                                             \
  } while (0)

#define ESP_LOGE(tag, format, ...)       ESP_LOG_LEVEL_LOCAL(ESP_LOG_ERROR, tag, format, ##__VA_ARGS__)
#define ESP_LOGW(tag, format, ...)       ESP_LOG_LEVEL_LOCAL(ESP_LOG_WARN, tag, format, ##__VA_ARGS__)
#define ESP_LOGI(tag, format, ...)       ESP_LOG_LEVEL_LOCAL(ESP_LOG_INFO, tag, format, ##__VA_ARGS__)
#define ESP_LOGD(tag, format, ...)       ESP_LOG_LEVEL_LOCAL(ESP_LOG_DEBUG, tag, format, ##__VA_ARGS__)
#define ESP_LOGV(tag, format, ...)       ESP_LOG_LEVEL_LOCAL(ESP_LOG_VERBOSE, tag, format, ##__VA_ARGS__)

#define ESP_EARLY_LOGE(tag, format, ...) ESP_LOGE(tag, format, ##__VA_ARGS__)
#define ESP_EARLY_LOGW(tag, format, ...) ESP_LOGW(tag, format, ##__VA_ARGS__)
#define ESP_EARLY_LOGI(tag, format, ...) ESP_LOGI(tag, format, ##__VA_ARGS__)
#define ESP_EARLY_LOGD(tag, format, ...) ESP_LOGD(tag, format, ##__VA_ARGS__)
#define ESP_EARLY_LOGV(tag, format, ...) ESP_LOGV(tag, format, ##__VA_ARGS__)

#define ESP_DRAM_LOGE(tag, format, ...)  ESP_LOGE(tag, format, ##__VA_ARGS__)
#define ESP_DRAM_LOGW(tag, format, ...)  ESP_LOGW(tag, format, ##__VA_ARGS__)
#define ESP_DRAM_LOGI(tag, format, ...)  ESP_LOGI(tag, format, ##__VA_ARGS__)
#define ESP_DRAM_LOGD(tag, format, ...)  ESP_LOGD(tag, format, ##__VA_ARGS__)
#define ESP_DRAM_LOGV(tag, format, ...)  ESP_LOGV(tag, format, ##__VA_ARGS__)

#define ESP_LOG_BUFFER_HEX_LEVEL(tag, buffer, buff_len, level)             \
  do {                                                                     \
    if (LOG_LOCAL_LEVEL >= (level)) {                                      \
      esp_log_buffer_hex_internal((tag), (buffer), (buff_len), (level));   \
    }                                                                      \
  } while (0)

#define ESP_LOG_BUFFER_HEX(tag, buffer, buff_len) ESP_LOG_BUFFER_HEX_LEVEL(tag, buffer, buff_len, ESP_LOG_INFO)
