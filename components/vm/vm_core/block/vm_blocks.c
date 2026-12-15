/**
 * @file vm_blocks.c
 * @brief The block palette: fills the table of block types from the linker set vm_block_types.
 */
#include "vm_blocks.h"

#include <assert.h>
#include <string.h>

/** @brief The palette: block type number to palette entry, NULL where no block type has the number. */
const vm_block_type_t* g_vm_block_types[VM_BLOCK_TYPES_MAX];

// Every VM_BLOCK_TYPE_DEFINE, gathered by the linker (vm_core.lf).
LINKER_SET_DEFINE(vm_block_types, vm_block_type_p);

/* The number's range is checked where a block defines it (VM_BLOCK_TYPE_DEFINE), and a type defined twice under one
   name fails to link. The asserts here catch two different types with one number, and a type without a body. */
void vm_block_types_init(void) {
  memset(g_vm_block_types, 0, sizeof(g_vm_block_types));
  LINKER_SET_FOREACH(vm_block_types, vm_block_type_p, it) {
    const vm_block_type_t* type = *it;
    if (type == NULL) continue;  // the host's linker pads between the entries of two objects (linker_set.h)
    assert(type->run != NULL && "a block type without a body");
    assert(g_vm_block_types[type->id] == NULL && "two block types with one number (VM_BLOCK_TYPE_DEFINE)");
    g_vm_block_types[type->id] = type;
  }
}
