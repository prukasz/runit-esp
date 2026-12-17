/**
 * @file esp_attr.h
 * @brief ESP-IDF's `esp_attr.h` on the host: the placement attributes place nothing (the host has one memory), the
 *        others keep their meaning.
 */
#pragma once

#define ROMFN_ATTR
#define IRAM_ATTR
#define FORCE_IRAM_ATTR
#define DRAM_ATTR
#define IRAM_DATA_ATTR
#define IRAM_BSS_ATTR
#define NOLOAD_ATTR
#define RTC_DATA_ATTR
#define RTC_NOINIT_ATTR
#define RTC_RODATA_ATTR
#define RTC_SLOW_ATTR
#define RTC_IRAM_ATTR
#define RTC_FAST_ATTR
#define EXT_RAM_BSS_ATTR
#define EXT_RAM_NOINIT_ATTR
#define __NOINIT_ATTR
#define COREDUMP_DRAM_ATTR
#define COREDUMP_IRAM_DATA_ATTR

#define WORD_ALIGNED_ATTR      __attribute__((aligned(4)))
#define DMA_ATTR               WORD_ALIGNED_ATTR
#define DRAM_DMA_ALIGNED_ATTR  WORD_ALIGNED_ATTR
#define PACKED_ATTR            __attribute__((packed))
#define FORCE_INLINE_ATTR      static inline __attribute__((always_inline))
#define NOINLINE_ATTR          __attribute__((noinline))
#define DRAM_STR(str)          (str)
