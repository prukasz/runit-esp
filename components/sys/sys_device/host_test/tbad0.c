/**
 * @file tbad0.c
 * @brief tbad0, a test driver whose op table has the first of the registry's ops (SUSPEND): the registry asserts when
 *        it finds the type (test_badtype0.c). Never created by another test file.
 */
#include "devtest.h"

SYS_DEVICE_TYPE_DECLARE(TBAD0, 0x7F04)
_Static_assert(TBAD0_TYPE == TBAD0_TYPE_ID, "devtest.h names the type");

/** @brief The driver's struct. */
typedef struct {
  uint8_t id;
} tbad0_t;

#define SYS_DEVICE_CTX tbad0_t

OP_DECLARE_WRITE(CONTRACT_SYS_DEVICE, OP_SUSPEND) {
  return NULL;
}

OP_DECLARE_WRITE(TC, OP_ALWAYS) {
  return NULL;
}

static err_h create(uint8_t id, tbad0_t* c, const tc_byte_t* cfg) {
  (void)cfg;
  c->id = id;
  return NULL;
}

static err_h hook(tbad0_t* c) {
  (void)c;
  return NULL;
}

/* The first of the registry's ops: a check that starts past the first row of the registry's table misses it. */
static const sys_device_op_t k_ops[] = {OP_ENTRY_W(TC, OP_ALWAYS), OP_ENTRY_W(CONTRACT_SYS_DEVICE, OP_SUSPEND)};

SYS_DEVICE_TYPE_DEFINE(TBAD0, tc_byte_t, create, hook, hook, k_ops)
