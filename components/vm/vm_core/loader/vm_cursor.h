/**
 * @file vm_cursor.h
 * @brief Bounds-checked reader over the tail of a wire record, record by record.
 *
 * Every step is bounds-checked: a record cut short is ERR_CMD_BAD_LEN {the bytes left, the bytes wanted}.
 */
#pragma once

#include <string.h>
#include "cmd.h"
#include "errors.h"

/** @brief A read position in a wire frame: the bytes, their length and how many were read. */
typedef struct {
  const uint8_t* data;  /**< The frame's bytes */
  size_t len;           /**< Frame length in bytes */
  size_t off;           /**< Bytes read so far (the next byte is at data[off]) */
} vm_cursor_t;

/**
 * @brief Checks that the next @p want bytes are in the frame.
 * @param c    Cursor (not moved).
 * @param want Bytes needed.
 * @return NULL when enough bytes are left, else ERR_CMD_BAD_LEN.
 */
static inline MUST_USE err_h vm_cursor_need(const vm_cursor_t* c, size_t want) {
  if (unlikely(want > c->len - c->off)) {
    return ERR_NEW(ERR_CMD_BAD_LEN, .got = (uint16_t)(c->len - c->off), .need = (uint16_t)want);
  }
  return NULL;
}

/**
 * @brief Takes the next @p want bytes in place (they may be unaligned) and moves past them.
 * @param[in,out] c    Cursor, advanced by @p want on success.
 * @param[out]    out  Receives a pointer to the bytes inside the frame.
 * @param         want Bytes to take.
 * @return NULL on success, or ERR_CMD_BAD_LEN when the frame is too short (the cursor does not move).
 */
static inline MUST_USE err_h vm_cursor_take(vm_cursor_t* c, const uint8_t** out, size_t want) {
  ERR_TRY(vm_cursor_need(c, want));
  *out = c->data + c->off;
  c->off += want;
  return NULL;
}

/**
 * @brief Copies the next @p want bytes to @p dst and moves past them.
 * @param[in,out] c    Cursor, advanced by @p want on success.
 * @param[out]    dst  Destination, at least @p want bytes.
 * @param         want Bytes to copy.
 * @return NULL on success, or ERR_CMD_BAD_LEN when the frame is too short.
 */
static inline MUST_USE err_h vm_cursor_read(vm_cursor_t* c, void* dst, size_t want) {
  const uint8_t* src = NULL;
  ERR_TRY(vm_cursor_take(c, &src, want));
  if (want) memcpy(dst, src, want);
  return NULL;
}
