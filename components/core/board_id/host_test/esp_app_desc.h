/**
 * @file esp_app_desc.h
 * @brief ESP-IDF's description of the running firmware (components/esp_app_format/include/esp_app_desc.h) for the
 *        host: the fields the firmware reads. The test sets them in `fake_app_desc` (fake_app_desc.c).
 */
#pragma once

#include <stdint.h>

/** @brief The firmware's description: what of ESP-IDF's struct the firmware reads. */
typedef struct {
  char version[32];             /**< The firmware's version */
  char project_name[32];        /**< The project's name */
  uint8_t app_elf_sha256[32];   /**< The SHA-256 of the firmware's ELF */
} esp_app_desc_t;

/** @brief The running firmware's description. */
const esp_app_desc_t* esp_app_get_description(void);

/** @brief What esp_app_get_description gives: the test writes it. */
extern esp_app_desc_t fake_app_desc;
