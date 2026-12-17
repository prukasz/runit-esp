/**
 * @file tbad.c
 * @brief tbad, a test driver whose op table has a registry op (OPS, the last of the registry's): the registry asserts
 *        when it finds the type (test_badtype.c). Never created by another test file.
 */
#include "devtest.h"

SYS_DEVICE_TYPE_DECLARE(TBAD, 0x7F03)
_Static_assert(TBAD_TYPE == TBAD_TYPE_ID, "devtest.h names the type");

/** @brief The driver's struct. */
typedef struct {
  uint8_t id;
} tbad_t;

#define SYS_DEVICE_CTX tbad_t

OP_DECLARE_READ(CONTRACT_SYS_DEVICE, OP_OPS) {
  return NULL;
}

OP_DECLARE_WRITE(TC, OP_ALWAYS) {
  return NULL;
}

static err_h create(uint8_t id, tbad_t* c, const tc_byte_t* cfg) {
  (void)cfg;
  c->id = id;
  return NULL;
}

static err_h hook(tbad_t* c) {
  (void)c;
  return NULL;
}

/* The registry op last, and the last of the registry's: a check that stops at the first row of either table misses
 * it. */
static const sys_device_op_t k_ops[] = {OP_ENTRY_W(TC, OP_ALWAYS), OP_ENTRY_R(CONTRACT_SYS_DEVICE, OP_OPS)};

SYS_DEVICE_TYPE_DEFINE(TBAD, tc_byte_t, create, hook, hook, k_ops)
