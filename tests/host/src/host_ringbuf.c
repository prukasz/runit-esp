/**
 * @file host_ringbuf.c
 * @brief ESP-IDF's no-split ring buffer on the host (freertos/ringbuf.h).
 *
 * The item logic is ESP-IDF v6.1's components/esp_ringbuf/ringbuf.c (Apache-2.0, Espressif) for no-split buffers,
 * kept step for step: the acquire, write, read and free pointers, the 8-byte item header, 4-byte alignment, the dummy
 * item that marks a wrap, completion and return in any order, and the full flag. The header is fixed at 8 bytes (two
 * 32-bit words), as on the board, so sizes match whatever the host's size_t is. Waiting goes through the host
 * scheduler (src/host_freertos.c) instead of the kernel's event lists. A broken invariant fails the test, where the
 * board would assert.
 */
#include <string.h>

#include "freertos/ringbuf.h"

#include "esp_heap_caps.h"
#include "host_internal.h"
#include "host_test.h"

#define RB_ALIGN_MASK         ((size_t)3)
#define RB_ALIGN(size)        (((size) + RB_ALIGN_MASK) & ~RB_ALIGN_MASK)
#define RB_ALIGNED(ptr)       (((uintptr_t)(ptr) & RB_ALIGN_MASK) == 0)

#define RB_BUFFER_FULL_FLAG   ((uint32_t)4) /**< acquire pointer == free pointer, and every byte is taken */
#define RB_BUFFER_STATIC_FLAG ((uint32_t)8) /**< the caller's memory */

#define RB_ITEM_FREE_FLAG     ((uint32_t)1) /**< received and returned */
#define RB_ITEM_DUMMY_FLAG    ((uint32_t)2) /**< from here to the end is unused: go on at the start */
#define RB_ITEM_WRITTEN_FLAG  ((uint32_t)8) /**< completed by the sender */

/** @brief The header in front of every item: 8 bytes, as on the board. */
typedef struct {
  uint32_t len;   /**< the item's length */
  uint32_t flags; /**< RB_ITEM_* */
} rb_header_t;

#define RB_HEADER_SIZE        sizeof(rb_header_t)

/** @brief A ring buffer. */
typedef struct {
  size_t size;           /**< bytes of storage */
  size_t max_item;       /**< the largest item it can ever hold */
  uint32_t flags;        /**< RB_BUFFER_* */
  uint8_t* acquire;      /**< where the next item is reserved */
  uint8_t* write;        /**< the oldest item not yet completed (or the acquire pointer) */
  uint8_t* read;         /**< the next item to receive */
  uint8_t* free;         /**< the oldest item not yet returned */
  uint8_t* head;         /**< the start of storage */
  uint8_t* tail;         /**< its end */
  size_t items_waiting;  /**< completed and not yet received */
  portMUX_TYPE mux;      /**< as on the board; counted only */
} ringbuf_t;

_Static_assert(sizeof(ringbuf_t) <= sizeof(StaticRingbuffer_t), "StaticRingbuffer_t is too small for ringbuf_t");
_Static_assert(RB_HEADER_SIZE == 8, "the item header is 8 bytes, as on the board");

/** @brief Fails the test when `cond` is false: the board's configASSERT. */
#define RB_CHECK(cond)                                                                            \
  do {                                                                                            \
    if (!(cond)) {                                                                                \
      host_fail("ring buffer: %s (%s:%d)", #cond, __FILE__, __LINE__);                            \
    }                                                                                             \
  } while (0)

static rb_header_t* header_at(uint8_t* p) {
  return (rb_header_t*)(void*)p;
}

/* ---- ESP-IDF's no-split logic ----------------------------------------------------------------------------------- */

static void init(ringbuf_t* rb, size_t size, uint8_t* storage) {
  *rb = (ringbuf_t){
      .size = size,
      .head = storage,
      .tail = storage + size,
      .free = storage,
      .read = storage,
      .write = storage,
      .acquire = storage,
      /* worst case: every pointer half way through */
      .max_item = RB_ALIGN(size / 2) - RB_HEADER_SIZE,
  };
  portMUX_INITIALIZE(&rb->mux);
}

/** @brief prvCheckItemFitsDefault for no-split buffers. */
static bool item_fits(const ringbuf_t* rb, size_t len) {
  RB_CHECK(RB_ALIGNED(rb->acquire));
  RB_CHECK(rb->acquire >= rb->head && rb->acquire < rb->tail);
  const size_t total = RB_ALIGN(len) + RB_HEADER_SIZE;
  if (rb->acquire == rb->free) {
    return (rb->flags & RB_BUFFER_FULL_FLAG) == 0; /* empty, or full */
  }
  if (rb->free > rb->acquire) {
    return total <= (size_t)(rb->free - rb->acquire); /* free space does not wrap */
  }
  if (total <= (size_t)(rb->tail - rb->acquire)) {
    return true; /* fits before the end */
  }
  return total <= (size_t)(rb->free - rb->head); /* fits after wrapping */
}

/** @brief prvAcquireItemNoSplit: reserves room; the caller checked that it fits. */
static uint8_t* acquire_item(ringbuf_t* rb, size_t len) {
  const size_t aligned = RB_ALIGN(len);
  const size_t rem = (size_t)(rb->tail - rb->acquire);
  RB_CHECK(RB_ALIGNED(rb->acquire));
  RB_CHECK(rb->acquire >= rb->head && rb->acquire < rb->tail);
  RB_CHECK(rem >= RB_HEADER_SIZE);

  if (rem < aligned + RB_HEADER_SIZE) {
    /* the rest does not hold the item: mark it dummy and wrap */
    rb_header_t* dummy = header_at(rb->acquire);
    dummy->flags = RB_ITEM_DUMMY_FLAG;
    dummy->len = 0;
    rb->acquire = rb->head;
  }
  rb_header_t* h = header_at(rb->acquire);
  h->len = (uint32_t)len;
  h->flags = 0;
  uint8_t* item = rb->acquire + RB_HEADER_SIZE;
  rb->acquire += RB_HEADER_SIZE + aligned;
  if ((size_t)(rb->tail - rb->acquire) < RB_HEADER_SIZE) {
    rb->acquire = rb->head; /* no room for a header before the end */
  }
  if (rb->acquire == rb->free) {
    rb->flags |= RB_BUFFER_FULL_FLAG;
  }
  return item;
}

/** @brief prvSendItemDoneNoSplit: marks an item written and moves the write pointer past written items. */
static void item_done(ringbuf_t* rb, uint8_t* item) {
  RB_CHECK(RB_ALIGNED(item));
  RB_CHECK(item >= rb->head && item <= rb->tail);
  rb_header_t* cur = header_at(item - RB_HEADER_SIZE);
  RB_CHECK(cur->len <= rb->max_item);
  RB_CHECK((cur->flags & RB_ITEM_DUMMY_FLAG) == 0);
  RB_CHECK((cur->flags & RB_ITEM_WRITTEN_FLAG) == 0); /* completed twice */
  cur->flags |= RB_ITEM_WRITTEN_FLAG;
  rb->items_waiting++;

  cur = header_at(rb->write);
  while ((cur->flags & (RB_ITEM_WRITTEN_FLAG | RB_ITEM_DUMMY_FLAG)) != 0) {
    if (cur->flags & RB_ITEM_DUMMY_FLAG) {
      cur->flags |= RB_ITEM_WRITTEN_FLAG;
      rb->write = rb->head;
    } else {
      rb->write += RB_ALIGN(cur->len) + RB_HEADER_SIZE;
      RB_CHECK(rb->write <= rb->head + rb->size);
    }
    if ((size_t)(rb->tail - rb->write) < RB_HEADER_SIZE) {
      rb->write = rb->head;
    }
    if (rb->write == rb->acquire) {
      break;
    }
    cur = header_at(rb->write);
  }
}

/** @brief prvCheckItemAvail for no-split buffers. */
static bool item_available(const ringbuf_t* rb) {
  if (rb->items_waiting > 0 && (rb->read != rb->write || (rb->flags & RB_BUFFER_FULL_FLAG))) {
    return (header_at(rb->read)->flags & RB_ITEM_WRITTEN_FLAG) != 0;
  }
  return false;
}

/** @brief prvGetItemDefault: takes the next item; the caller checked that one is there. */
static void* get_item(ringbuf_t* rb, size_t* len) {
  rb_header_t* h = header_at(rb->read);
  RB_CHECK(RB_ALIGNED(rb->read));
  RB_CHECK(rb->read >= rb->head && rb->read < rb->tail);
  RB_CHECK(h->len <= rb->max_item || (h->flags & RB_ITEM_DUMMY_FLAG));
  if (h->flags & RB_ITEM_DUMMY_FLAG) {
    rb->read = rb->head;
    h = header_at(rb->read);
    RB_CHECK(h->len <= rb->max_item);
  }
  uint8_t* item = rb->read + RB_HEADER_SIZE;
  RB_CHECK(item >= rb->head && (h->len == 0 ? item <= rb->tail : item < rb->tail));
  *len = h->len;
  rb->items_waiting--;
  rb->read += RB_HEADER_SIZE + RB_ALIGN(h->len);
  if ((size_t)(rb->tail - rb->read) < RB_HEADER_SIZE) {
    rb->read = rb->head;
  }
  return item;
}

/** @brief prvReturnItemDefault: marks an item free and moves the free pointer past free items. */
static void return_item(ringbuf_t* rb, uint8_t* item) {
  RB_CHECK(RB_ALIGNED(item));
  RB_CHECK(item >= rb->head && item <= rb->tail);
  rb_header_t* cur = header_at(item - RB_HEADER_SIZE);
  RB_CHECK(cur->len <= rb->max_item);
  RB_CHECK((cur->flags & RB_ITEM_DUMMY_FLAG) == 0);
  RB_CHECK((cur->flags & RB_ITEM_FREE_FLAG) == 0); /* returned twice */
  cur->flags |= RB_ITEM_FREE_FLAG;

  cur = header_at(rb->free);
  /* one step is allowed when full (to free the oldest) or empty (to skip a free item at the free pointer) */
  bool allow = (rb->flags & RB_BUFFER_FULL_FLAG) != 0 || rb->items_waiting == 0;
  bool freed_any = false;
  while ((cur->flags & (RB_ITEM_FREE_FLAG | RB_ITEM_DUMMY_FLAG)) != 0 && (rb->free != rb->read || allow)) {
    allow = false;
    freed_any = true;
    if (cur->flags & RB_ITEM_DUMMY_FLAG) {
      cur->flags |= RB_ITEM_FREE_FLAG;
      rb->free = rb->head;
    } else {
      rb->free += RB_ALIGN(cur->len) + RB_HEADER_SIZE;
      RB_CHECK(rb->free <= rb->head + rb->size);
    }
    if ((size_t)(rb->tail - rb->free) < RB_HEADER_SIZE) {
      rb->free = rb->head;
    }
    cur = header_at(rb->free);
  }
  if ((rb->flags & RB_BUFFER_FULL_FLAG) && freed_any) {
    rb->flags &= ~RB_BUFFER_FULL_FLAG;
  }
}

/** @brief prvGetCurMaxSizeNoSplit: the largest item that fits now. */
static size_t cur_max_size(const ringbuf_t* rb) {
  if (rb->flags & RB_BUFFER_FULL_FLAG) {
    return 0;
  }
  ptrdiff_t free_size;
  if (rb->acquire < rb->free) {
    free_size = rb->free - rb->acquire;
  } else {
    /* the larger contiguous part: a no-split item needs contiguous room */
    const ptrdiff_t a = rb->tail - rb->acquire;
    const ptrdiff_t b = rb->free - rb->head;
    free_size = a > b ? a : b;
  }
  free_size -= (ptrdiff_t)RB_HEADER_SIZE;
  if (free_size < 0) {
    return 0;
  }
  return (size_t)free_size > rb->max_item ? rb->max_item : (size_t)free_size;
}

/* ---- waiting ---------------------------------------------------------------------------------------------------- */

/** @brief A send or acquire that waits for room. */
typedef struct {
  ringbuf_t* rb;        /**< the ring buffer */
  const void* data;     /**< what is copied in, for a send */
  size_t len;           /**< its length */
  void** acquired;      /**< where the reserved item goes, for an acquire */
} send_op_t;

static bool sent(void* p) {
  send_op_t* op = p;
  portENTER_CRITICAL(&op->rb->mux);
  const bool fits = item_fits(op->rb, op->len);
  if (fits) {
    uint8_t* item = acquire_item(op->rb, op->len);
    if (op->acquired != NULL) {
      *op->acquired = item;
    } else {
      if (op->len > 0) {
        memcpy(item, op->data, op->len);
      }
      item_done(op->rb, item);
    }
  }
  portEXIT_CRITICAL(&op->rb->mux);
  return fits;
}

/** @brief A receive that waits for an item. */
typedef struct {
  ringbuf_t* rb;        /**< the ring buffer */
  size_t* len;          /**< where its length goes */
  void* item;           /**< the item received */
} receive_op_t;

static bool received(void* p) {
  receive_op_t* op = p;
  portENTER_CRITICAL(&op->rb->mux);
  const bool there = item_available(op->rb);
  if (there) {
    op->item = get_item(op->rb, op->len);
  }
  portEXIT_CRITICAL(&op->rb->mux);
  return there;
}

/* ---- the API ---------------------------------------------------------------------------------------------------- */

/** @brief Fails the test for a kind the model does not have. */
static void require_nosplit(RingbufferType_t type) {
  if (type == RINGBUF_TYPE_ALLOWSPLIT || type == RINGBUF_TYPE_BYTEBUF) {
    host_fail("ring buffer: only RINGBUF_TYPE_NOSPLIT is modelled on the host");
  }
  RB_CHECK(type < RINGBUF_TYPE_MAX);
}

RingbufHandle_t xRingbufferCreate(size_t xBufferSize, RingbufferType_t xBufferType) {
  RB_CHECK(xBufferSize > 0);
  require_nosplit(xBufferType);
  const size_t size = RB_ALIGN(xBufferSize);
  ringbuf_t* rb = heap_caps_calloc(1, sizeof(*rb), MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL);
  uint8_t* storage = heap_caps_malloc(size, MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL);
  if (rb == NULL || storage == NULL) {
    heap_caps_free(rb);
    heap_caps_free(storage);
    return NULL;
  }
  init(rb, size, storage);
  return rb;
}

RingbufHandle_t xRingbufferCreateNoSplit(size_t xItemSize, size_t xItemNum) {
  return xRingbufferCreate((RB_ALIGN(xItemSize) + RB_HEADER_SIZE) * xItemNum, RINGBUF_TYPE_NOSPLIT);
}

RingbufHandle_t xRingbufferCreateStatic(size_t xBufferSize, RingbufferType_t xBufferType,
                                        uint8_t* pucRingbufferStorage, StaticRingbuffer_t* pxStaticRingbuffer) {
  RB_CHECK(xBufferSize > 0);
  require_nosplit(xBufferType);
  RB_CHECK(pucRingbufferStorage != NULL && pxStaticRingbuffer != NULL);
  RB_CHECK(RB_ALIGNED(xBufferSize));
  RB_CHECK(RB_ALIGNED(pucRingbufferStorage));
  ringbuf_t* rb = (ringbuf_t*)(void*)pxStaticRingbuffer;
  init(rb, xBufferSize, pucRingbufferStorage);
  rb->flags |= RB_BUFFER_STATIC_FLAG;
  return rb;
}

BaseType_t xRingbufferSend(RingbufHandle_t xRingbuffer, const void* pvItem, size_t xItemSize, TickType_t xTicksToWait) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  RB_CHECK(pvItem != NULL || xItemSize == 0);
  if (xItemSize > rb->max_item) {
    return pdFALSE; /* never fits */
  }
  send_op_t op = {.rb = rb, .data = pvItem, .len = xItemSize};
  return host_wait_until(sent, &op, xTicksToWait, "xRingbufferSend") ? pdTRUE : pdFALSE;
}

BaseType_t xRingbufferSendFromISR(RingbufHandle_t xRingbuffer, const void* pvItem, size_t xItemSize,
                                  BaseType_t* pxHigherPriorityTaskWoken) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  RB_CHECK(pvItem != NULL || xItemSize == 0);
  if (pxHigherPriorityTaskWoken != NULL) {
    *pxHigherPriorityTaskWoken = pdFALSE;
  }
  if (xItemSize > rb->max_item) {
    return pdFALSE;
  }
  send_op_t op = {.rb = rb, .data = pvItem, .len = xItemSize};
  return sent(&op) ? pdTRUE : pdFALSE;
}

BaseType_t xRingbufferSendAcquire(RingbufHandle_t xRingbuffer, void** ppvItem, size_t xItemSize,
                                  TickType_t xTicksToWait) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  RB_CHECK(ppvItem != NULL);
  *ppvItem = NULL;
  if (xItemSize > rb->max_item) {
    return pdFALSE;
  }
  send_op_t op = {.rb = rb, .len = xItemSize, .acquired = ppvItem};
  return host_wait_until(sent, &op, xTicksToWait, "xRingbufferSendAcquire") ? pdTRUE : pdFALSE;
}

BaseType_t xRingbufferSendComplete(RingbufHandle_t xRingbuffer, void* pvItem) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  RB_CHECK(pvItem != NULL);
  portENTER_CRITICAL(&rb->mux);
  item_done(rb, pvItem);
  portEXIT_CRITICAL(&rb->mux);
  return pdTRUE;
}

void* xRingbufferReceive(RingbufHandle_t xRingbuffer, size_t* pxItemSize, TickType_t xTicksToWait) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL && pxItemSize != NULL);
  receive_op_t op = {.rb = rb, .len = pxItemSize};
  return host_wait_until(received, &op, xTicksToWait, "xRingbufferReceive") ? op.item : NULL;
}

void* xRingbufferReceiveFromISR(RingbufHandle_t xRingbuffer, size_t* pxItemSize) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL && pxItemSize != NULL);
  receive_op_t op = {.rb = rb, .len = pxItemSize};
  return received(&op) ? op.item : NULL;
}

void vRingbufferReturnItem(RingbufHandle_t xRingbuffer, void* pvItem) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  RB_CHECK(pvItem != NULL);
  portENTER_CRITICAL(&rb->mux);
  return_item(rb, pvItem);
  portEXIT_CRITICAL(&rb->mux);
}

void vRingbufferReturnItemFromISR(RingbufHandle_t xRingbuffer, void* pvItem, BaseType_t* pxHigherPriorityTaskWoken) {
  if (pxHigherPriorityTaskWoken != NULL) {
    *pxHigherPriorityTaskWoken = pdFALSE;
  }
  vRingbufferReturnItem(xRingbuffer, pvItem);
}

esp_err_t vRingbufferReset(RingbufHandle_t xRingbuffer) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  if (rb->acquire != rb->write || rb->read != rb->free) {
    return ESP_ERR_INVALID_STATE; /* an item is reserved, or received and not returned */
  }
  rb->acquire = rb->write = rb->read = rb->free = rb->head;
  rb->items_waiting = 0;
  rb->flags &= ~RB_BUFFER_FULL_FLAG;
  return ESP_OK;
}

void vRingbufferDelete(RingbufHandle_t xRingbuffer) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  if ((rb->flags & RB_BUFFER_STATIC_FLAG) == 0) {
    heap_caps_free(rb->head);
    heap_caps_free(rb);
  }
}

size_t xRingbufferGetMaxItemSize(RingbufHandle_t xRingbuffer) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  return rb->max_item;
}

size_t xRingbufferGetCurFreeSize(RingbufHandle_t xRingbuffer) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  return cur_max_size(rb);
}

void vRingbufferGetInfo(RingbufHandle_t xRingbuffer, UBaseType_t* uxFree, UBaseType_t* uxRead, UBaseType_t* uxWrite,
                        UBaseType_t* uxAcquire, UBaseType_t* uxItemsWaiting) {
  ringbuf_t* rb = xRingbuffer;
  RB_CHECK(rb != NULL);
  if (uxFree != NULL) {
    *uxFree = (UBaseType_t)(rb->free - rb->head);
  }
  if (uxRead != NULL) {
    *uxRead = (UBaseType_t)(rb->read - rb->head);
  }
  if (uxWrite != NULL) {
    *uxWrite = (UBaseType_t)(rb->write - rb->head);
  }
  if (uxAcquire != NULL) {
    *uxAcquire = (UBaseType_t)(rb->acquire - rb->head);
  }
  if (uxItemsWaiting != NULL) {
    *uxItemsWaiting = (UBaseType_t)rb->items_waiting;
  }
}
