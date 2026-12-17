/**
 * @file fake_nvs.h
 * @brief The store's implementation in RAM (nvs_store_iface.h), for the suites that build nvs_store: what ESP-IDF's
 *        nvs_flash does that the firmware depends on, and the test's controls. Each value is kept whole or not at all.
 *
 * As nvs_flash: a partition must be initialised before a namespace of it opens; keys and namespaces are at most 15
 * characters (longer is ESP_ERR_NVS_KEY_TOO_LONG); a get of a key not there is ERR_NVS_NOT_FOUND, and into a buffer
 * smaller than the value ESP_ERR_NVS_INVALID_LENGTH; an erase of a key not there is ERR_NVS_NOT_FOUND.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "nvs_store.h"

/** @brief ESP-IDF's codes of nvs.h that the fake returns (in ERR_ESP_ERR). */
#define ESP_ERR_NVS_BASE           0x1100
#define ESP_ERR_NVS_NOT_INITIALIZED (ESP_ERR_NVS_BASE + 0x01)
#define ESP_ERR_NVS_INVALID_LENGTH (ESP_ERR_NVS_BASE + 0x0c)
#define ESP_ERR_NVS_KEY_TOO_LONG   (ESP_ERR_NVS_BASE + 0x09)

/** @brief What the fake holds at most: values, their bytes, namespaces. Past them a call fails the test. */
#define FAKE_NVS_VALUES      64
#define FAKE_NVS_VALUE_BYTES 512
#define FAKE_NVS_NAMESPACES  16

/** @brief The calls of the interface, for fake_nvs_fail. */
typedef enum {
  FAKE_NVS_INIT,
  FAKE_NVS_OPEN,
  FAKE_NVS_GET,
  FAKE_NVS_SET,
  FAKE_NVS_ERASE,
  FAKE_NVS_KEYS,
  FAKE_NVS_CALLS,
} fake_nvs_call_e;

/** @brief Forgets every partition, namespace and value, and every control: a board with a new, empty flash. */
void fake_nvs_reset(void);

/**
 * @brief Makes a coming call fail with ERR_ESP_ERR {ESP_FAIL}, changing nothing.
 * @param call  Which call.
 * @param after How many of them succeed first (0: the next one fails). One failure only.
 */
void fake_nvs_fail(fake_nvs_call_e call, uint32_t after);

/** @brief How many times `call` was made since the reset. */
uint32_t fake_nvs_calls(fake_nvs_call_e call);

/**
 * @brief Makes every set take `ticks` ticks, as a flash write does: the writer blocks (vTaskDelay) before the value is
 *        kept, so another task runs meanwhile. 0 (the default): at once.
 */
void fake_nvs_write_ticks(uint32_t ticks);
