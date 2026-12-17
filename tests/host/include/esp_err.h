/**
 * @file esp_err.h
 * @brief ESP-IDF's `esp_err.h` on the host: the same codes and checks (src/host_platform.c).
 */
#pragma once

#include <stdint.h>

#include "esp_compiler.h"

/** @brief An ESP-IDF error code. */
typedef int esp_err_t;

#define ESP_OK                   0
#define ESP_FAIL                 -1

#define ESP_ERR_NO_MEM           0x101
#define ESP_ERR_INVALID_ARG      0x102
#define ESP_ERR_INVALID_STATE    0x103
#define ESP_ERR_INVALID_SIZE     0x104
#define ESP_ERR_NOT_FOUND        0x105
#define ESP_ERR_NOT_SUPPORTED    0x106
#define ESP_ERR_TIMEOUT          0x107
#define ESP_ERR_INVALID_RESPONSE 0x108
#define ESP_ERR_INVALID_CRC      0x109
#define ESP_ERR_INVALID_VERSION  0x10A
#define ESP_ERR_INVALID_MAC      0x10B
#define ESP_ERR_NOT_FINISHED     0x10C
#define ESP_ERR_NOT_ALLOWED      0x10D

#define ESP_ERR_WIFI_BASE        0x3000
#define ESP_ERR_MESH_BASE        0x4000
#define ESP_ERR_FLASH_BASE       0x6000
#define ESP_ERR_HW_CRYPTO_BASE   0xc000
#define ESP_ERR_MEMPROT_BASE     0xd000

/**
 * @brief The name of a code.
 * @return The name of a code this header defines, or "UNKNOWN ERROR".
 */
const char* esp_err_to_name(esp_err_t code);

/** @brief Fails the test: what ESP_ERROR_CHECK does on the board is abort. Does not return. */
void _esp_error_check_failed(esp_err_t rc, const char* file, int line, const char* function, const char* expression)
    __attribute__((__noreturn__));

/** @brief Prints what ESP_ERROR_CHECK_WITHOUT_ABORT prints on the board, to stderr. */
void _esp_error_check_failed_without_abort(esp_err_t rc, const char* file, int line, const char* function,
                                           const char* expression);

/** @brief Fails the test when `x` is not ESP_OK. */
#define ESP_ERROR_CHECK(x)                                                     \
  do {                                                                         \
    esp_err_t err_rc_ = (x);                                                   \
    if (unlikely(err_rc_ != ESP_OK)) {                                         \
      _esp_error_check_failed(err_rc_, __FILE__, __LINE__, __func__, #x);      \
    }                                                                          \
  } while (0)

/** @brief Prints when `x` is not ESP_OK, and gives `x`. */
#define ESP_ERROR_CHECK_WITHOUT_ABORT(x)                                                 \
  ({                                                                                     \
    esp_err_t err_rc_ = (x);                                                             \
    if (unlikely(err_rc_ != ESP_OK)) {                                                   \
      _esp_error_check_failed_without_abort(err_rc_, __FILE__, __LINE__, __func__, #x);  \
    }                                                                                    \
    err_rc_;                                                                             \
  })
