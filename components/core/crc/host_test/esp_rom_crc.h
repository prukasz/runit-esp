/**
 * @file esp_rom_crc.h
 * @brief ESP-IDF's ROM CRC (components/esp_rom/include/esp_rom_crc.h) for the host: the little-endian CRC-32 only, the
 *        one the firmware calls. The ROM inverts on the way in and out, so 0 starts a CRC and a result goes on.
 */
#pragma once

#include <stdint.h>

/**
 * @brief CRC-32 (reflected, polynomial 0xEDB88320) of `len` bytes, going on from `crc`, as the chip's ROM computes it.
 * @param crc 0 to start one, else the CRC of the bytes before.
 * @param buf The bytes.
 * @param len How many.
 * @return The CRC of everything so far.
 */
uint32_t esp_rom_crc32_le(uint32_t crc, uint8_t const* buf, uint32_t len);
