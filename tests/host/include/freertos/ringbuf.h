/**
 * @file ringbuf.h
 * @brief ESP-IDF's `freertos/ringbuf.h` on the host (the model is src/host_ringbuf.c).
 *
 * The no-split ring buffer works as ESP-IDF v6.1's does, byte for byte: the same 8-byte item header, 4-byte
 * alignment, dummy item at the wrap, out-of-order completion and return, and the same free and maximum sizes. A
 * blocking send or receive waits through the host scheduler (src/host_freertos.c). Allow-split and byte buffers are
 * declared, as the firmware may name them, but creating one ends the test: they are not modelled.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/** @brief A ring buffer. */
typedef void* RingbufHandle_t;

/** @brief The kind of ring buffer. */
typedef enum {
  RINGBUF_TYPE_NOSPLIT = 0, /**< items stored whole and contiguous, 8-byte header each */
  RINGBUF_TYPE_ALLOWSPLIT,  /**< items split at the wrap: not modelled */
  RINGBUF_TYPE_BYTEBUF,     /**< a stream of bytes: not modelled */
  RINGBUF_TYPE_MAX,
} RingbufferType_t;

/** @brief Room for a ring buffer's control data (xRingbufferCreateStatic). Its content is private. */
typedef struct xSTATIC_RINGBUFFER {
  /** @cond */
  void* pvDummy1[8];
  size_t xDummy2[4];
  portMUX_TYPE muxDummy;
  /** @endcond */
} StaticRingbuffer_t;

/**
 * @brief Creates a ring buffer on the internal heap (esp_heap_caps.h counts it).
 * @param xBufferSize Its size in bytes, rounded up to 4.
 * @param xBufferType Its kind: only RINGBUF_TYPE_NOSPLIT is modelled.
 * @return The ring buffer, or NULL when the heap has no room.
 */
RingbufHandle_t xRingbufferCreate(size_t xBufferSize, RingbufferType_t xBufferType);

/**
 * @brief Creates a no-split ring buffer that holds exactly `xItemNum` items of `xItemSize` bytes.
 * @return The ring buffer, or NULL when the heap has no room.
 */
RingbufHandle_t xRingbufferCreateNoSplit(size_t xItemSize, size_t xItemNum);

/**
 * @brief Creates a ring buffer in the caller's memory.
 * @param xBufferSize Its size in bytes: a multiple of 4, or the test ends (as ESP-IDF asserts).
 * @param xBufferType Its kind: only RINGBUF_TYPE_NOSPLIT is modelled.
 * @param pucRingbufferStorage `xBufferSize` bytes, 4-byte aligned.
 * @param pxStaticRingbuffer Its control data.
 * @return The ring buffer.
 */
RingbufHandle_t xRingbufferCreateStatic(size_t xBufferSize, RingbufferType_t xBufferType,
                                        uint8_t* pucRingbufferStorage, StaticRingbuffer_t* pxStaticRingbuffer);

/**
 * @brief Copies an item in, waiting up to `xTicksToWait` for room.
 * @return pdTRUE when it was stored; pdFALSE when it is larger than the maximum item or no room came in time.
 */
BaseType_t xRingbufferSend(RingbufHandle_t xRingbuffer, const void* pvItem, size_t xItemSize, TickType_t xTicksToWait);

/**
 * @brief Copies an item in from an interrupt handler: never waits.
 * @param pxHigherPriorityTaskWoken Set to pdFALSE: no task preempts on the host.
 * @return pdTRUE when it was stored.
 */
BaseType_t xRingbufferSendFromISR(RingbufHandle_t xRingbuffer, const void* pvItem, size_t xItemSize,
                                  BaseType_t* pxHigherPriorityTaskWoken);

/**
 * @brief Reserves room for an item, which the caller fills and then completes (xRingbufferSendComplete).
 * @param ppvItem The item's bytes, or NULL when none were reserved.
 * @return pdTRUE when room was reserved.
 */
BaseType_t xRingbufferSendAcquire(RingbufHandle_t xRingbuffer, void** ppvItem, size_t xItemSize,
                                  TickType_t xTicksToWait);

/**
 * @brief Marks a reserved item as written, so it can be received.
 * @return pdTRUE.
 */
BaseType_t xRingbufferSendComplete(RingbufHandle_t xRingbuffer, void* pvItem);

/**
 * @brief Takes the oldest written item, waiting up to `xTicksToWait` for one. It stays in the ring until returned.
 * @param pxItemSize Set to the item's length.
 * @return The item's bytes, or NULL when none came in time.
 */
void* xRingbufferReceive(RingbufHandle_t xRingbuffer, size_t* pxItemSize, TickType_t xTicksToWait);

/** @brief xRingbufferReceive from an interrupt handler: never waits. */
void* xRingbufferReceiveFromISR(RingbufHandle_t xRingbuffer, size_t* pxItemSize);

/** @brief Gives a received item's room back. Items may be returned in any order. */
void vRingbufferReturnItem(RingbufHandle_t xRingbuffer, void* pvItem);

/** @brief vRingbufferReturnItem from an interrupt handler. */
void vRingbufferReturnItemFromISR(RingbufHandle_t xRingbuffer, void* pvItem, BaseType_t* pxHigherPriorityTaskWoken);

/**
 * @brief Empties the ring buffer.
 * @return ESP_OK, or ESP_ERR_INVALID_STATE while an item is reserved or received and not returned.
 */
esp_err_t vRingbufferReset(RingbufHandle_t xRingbuffer);

/** @brief Deletes a ring buffer; frees its memory unless it was created static. */
void vRingbufferDelete(RingbufHandle_t xRingbuffer);

/** @brief The largest item the ring buffer can ever hold. */
size_t xRingbufferGetMaxItemSize(RingbufHandle_t xRingbuffer);

/** @brief The largest item that fits now. */
size_t xRingbufferGetCurFreeSize(RingbufHandle_t xRingbuffer);

/**
 * @brief Where the ring buffer's pointers are, as offsets from its start, and how many items wait to be received.
 *        Any pointer argument may be NULL.
 */
void vRingbufferGetInfo(RingbufHandle_t xRingbuffer, UBaseType_t* uxFree, UBaseType_t* uxRead, UBaseType_t* uxWrite,
                        UBaseType_t* uxAcquire, UBaseType_t* uxItemsWaiting);
