/**
 * @file esp_rom_sys.h
 * @brief The ROM's busy-wait, as the time suite sees it: the calls are counted, no time passes.
 */
#pragma once

#include <stdint.h>

/** @brief The ROM's busy-wait: kept by fake_clock.c. */
void esp_rom_delay_us(uint32_t us);

/** @brief How many times esp_rom_delay_us was called since fake_clock_put, and with what the last time. */
uint32_t fake_rom_delays(uint32_t* last_us);
