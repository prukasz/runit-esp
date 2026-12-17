/**
 * @file fake_rom_crc.c
 * @brief The chip ROM's CRC-32 (esp_rom_crc.h) on the host: bit by bit, the zlib / IEEE algorithm the ROM's table
 *        implements.
 */
#include "esp_rom_crc.h"

uint32_t esp_rom_crc32_le(uint32_t crc, uint8_t const* buf, uint32_t len) {
  crc = ~crc;
  for (uint32_t i = 0; i < len; i++) {
    crc ^= buf[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
  }
  return ~crc;
}
