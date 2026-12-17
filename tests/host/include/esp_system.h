/**
 * @file esp_system.h
 * @brief ESP-IDF's `esp_system.h` on the host (src/host_platform.c).
 *
 * esp_restart never returns, as on the board: inside HOST_EXPECT_RESTART (host_platform.h) it ends the statement
 * there, anywhere else it fails the test.
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

/** @brief Why the chip started. */
typedef enum {
  ESP_RST_UNKNOWN,
  ESP_RST_POWERON,
  ESP_RST_EXT,
  ESP_RST_SW,
  ESP_RST_PANIC,
  ESP_RST_INT_WDT,
  ESP_RST_TASK_WDT,
  ESP_RST_WDT,
  ESP_RST_DEEPSLEEP,
  ESP_RST_BROWNOUT,
  ESP_RST_SDIO,
  ESP_RST_USB,
  ESP_RST_JTAG,
  ESP_RST_EFUSE,
  ESP_RST_PWR_GLITCH,
  ESP_RST_CPU_LOCKUP,
} esp_reset_reason_t;

/** @brief Restarts the chip. Does not return. */
void esp_restart(void) __attribute__((__noreturn__));

/** @brief Why the chip started: ESP_RST_POWERON unless the test set another (host_reset_reason_set). */
esp_reset_reason_t esp_reset_reason(void);

/** @brief The free bytes of the heap (MALLOC_CAP_DEFAULT). */
uint32_t esp_get_free_heap_size(void);

/** @brief The free bytes of internal RAM (MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL). */
uint32_t esp_get_free_internal_heap_size(void);

/** @brief The least free bytes of the heap, ever (MALLOC_CAP_DEFAULT). */
uint32_t esp_get_minimum_free_heap_size(void);
