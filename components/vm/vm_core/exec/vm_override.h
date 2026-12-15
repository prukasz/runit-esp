/**
 * @file vm_override.h
 * @brief Runtime variable override queue: accepts scalar/array updates from Core 0 and applies them at scan start.
 */

#pragma once
#include <sdkconfig.h>
#include "errors.h"

/** @brief Variable-length override record queued in the ringbuffer. */
typedef struct __attribute__((packed)) {
  uint16_t id;        /**< Target VM object ID */
  uint16_t start_idx; /**< Starting element index */
  uint16_t len;       /**< Payload byte length */
  uint8_t data[];     /**< Override bytes */
} vm_override_record_t;

/**
 * @brief Enqueue a runtime variable update record (called from Core 0 decoder).
 * Validates object existence, scalar/array type, user protection, mutability,
 * and bounds before enqueueing. VM_OBJ_PTR is rejected: pointer relinking must
 * resolve child IDs through the loader/link API rather than copy wire bytes
 * into native pointer slots.
 * Supports arbitrary variable-length scalar/array data up to buffer capacity.
 * @param[in] id        Target object ID.
 * @param[in] start_idx Starting element index.
 * @param[in] data      Override payload bytes.
 * @param[in] len       Payload length in bytes.
 * @return NULL when queued, or validation/allocation error.
 */
MUST_USE err_h vm_override_post(uint16_t id, uint16_t start_idx, const uint8_t* data, uint16_t len);

/**
 * @brief Drain and apply all pending runtime variable updates (called from Core 1 at scan boundary).
 * Revalidates the queued record and target, then copies data to object payload,
 * so every block of the pass reads the new value. Malformed or stale
 * records are reported and discarded without modifying an object.
 */
void vm_override_drain(void);

/**
 * @brief Reset the override queue.
 */
void vm_override_reset(void);
