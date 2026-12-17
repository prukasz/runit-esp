/**
 * @file esp_heap_caps.h
 * @brief ESP-IDF's `esp_heap_caps.h` on the host (src/host_heap.c).
 *
 * Two pools stand for the board's memory: internal RAM (HOST_HEAP_INTERNAL_BYTES, default 320 KiB) and, when
 * the sdkconfig has CONFIG_SPIRAM, PSRAM (HOST_HEAP_SPIRAM_BYTES, default 8 MiB). An allocation takes the first
 * pool, internal first, that has every capability asked for, and fails when that pool has no room left. Each pool
 * counts its free and least-ever-free bytes; there is no fragmentation, so the largest free block is the free size.
 * Every block is tracked: freeing one twice, or memory heap_caps did not give, fails the test. A test can make
 * allocations fail and check for leaks (host_platform.h).
 *
 * Kernel objects (queues, tasks, ...) come from the kernel's own heap (pvPortMalloc, vendor/fake-freertos), not from
 * these pools; ring buffers (freertos/ringbuf.h) come from the internal pool, as on the board.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#define MALLOC_CAP_EXEC          (1 << 0)
#define MALLOC_CAP_32BIT         (1 << 1)
#define MALLOC_CAP_8BIT          (1 << 2)
#define MALLOC_CAP_DMA           (1 << 3)
#define MALLOC_CAP_PID2          (1 << 4)
#define MALLOC_CAP_PID3          (1 << 5)
#define MALLOC_CAP_PID4          (1 << 6)
#define MALLOC_CAP_PID5          (1 << 7)
#define MALLOC_CAP_PID6          (1 << 8)
#define MALLOC_CAP_PID7          (1 << 9)
#define MALLOC_CAP_SPIRAM        (1 << 10)
#define MALLOC_CAP_INTERNAL      (1 << 11)
#define MALLOC_CAP_DEFAULT       (1 << 12)
#define MALLOC_CAP_IRAM_8BIT     (1 << 13)
#define MALLOC_CAP_RETENTION     (1 << 14)
#define MALLOC_CAP_RTCRAM        (1 << 15)
#define MALLOC_CAP_SPM           (1 << 16)
#define MALLOC_CAP_DMA_DESC_AHB  (1 << 17)
#define MALLOC_CAP_DMA_DESC_AXI  (1 << 18)
#define MALLOC_CAP_CACHE_ALIGNED (1 << 19)
#define MALLOC_CAP_SIMD          (1 << 20)
#define MALLOC_CAP_INVALID       (1u << 31)

/** @brief Allocates `size` bytes with `caps`. @return The block, or NULL. */
void* heap_caps_malloc(size_t size, uint32_t caps);

/** @brief Allocates `n` zeroed elements of `size` bytes with `caps`. @return The block, or NULL. */
void* heap_caps_calloc(size_t n, size_t size, uint32_t caps);

/** @brief Resizes a block, keeping its content, in a pool with `caps`. @return The block, or NULL (the old one stays). */
void* heap_caps_realloc(void* ptr, size_t size, uint32_t caps);

/**
 * @brief Allocates `size` bytes aligned to `alignment` (a power of two) with `caps`.
 * @return The block, or NULL.
 */
void* heap_caps_aligned_alloc(size_t alignment, size_t size, uint32_t caps);

/** @brief heap_caps_aligned_alloc, zeroed. */
void* heap_caps_aligned_calloc(size_t alignment, size_t n, size_t size, uint32_t caps);

/** @brief Frees a block from any heap_caps call; NULL does nothing. */
void heap_caps_free(void* ptr);

/** @brief Frees a block from heap_caps_aligned_alloc. */
void heap_caps_aligned_free(void* ptr);

/** @brief The free bytes of every pool that has `caps`. */
size_t heap_caps_get_free_size(uint32_t caps);

/** @brief The least free bytes, ever, of every pool that has `caps`. */
size_t heap_caps_get_minimum_free_size(uint32_t caps);

/** @brief The size of every pool that has `caps`. */
size_t heap_caps_get_total_size(uint32_t caps);

/** @brief The largest block one allocation with `caps` can get now. */
size_t heap_caps_get_largest_free_block(uint32_t caps);
