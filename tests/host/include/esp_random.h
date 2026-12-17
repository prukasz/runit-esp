/**
 * @file esp_random.h
 * @brief ESP-IDF's `esp_random.h` on the host (src/host_platform.c): a seeded generator, the same sequence on every
 *        run. A test can set the seed or the exact next values (host_platform.h).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

/** @brief The next random word. */
uint32_t esp_random(void);

/** @brief Fills `len` bytes with random words, lowest byte first. */
void esp_fill_random(void* buf, size_t len);
