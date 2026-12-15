/**
 * @file vm_screen_router.c
 * @brief Remote interface of vm_screen_adapter (router/vm_screen_router.h): maps VM_SCREEN_OPERATIONS onto
 *        vm_screen_adapter_* and self-registers under MODULE_ID_VM_SCREEN.
 */
#include "vm_screen_router.h"

/** @brief OP_BIND: binds a value to a widget's property (vm_screen_adapter_bind). */
ROUTER_WRITE(VM_SCREEN, OP_BIND) {
  return vm_screen_adapter_bind(args->obj_id, args->idx, args->board, args->widget_id, args->prop, args->mode);
}

/** @brief OP_BIND_TEMPLATE: binds a text template to a label's TEXT (vm_screen_adapter_bind_template); the template
 * bytes are the request's tail. */
ROUTER_WRITE_TAIL(VM_SCREEN, OP_BIND_TEMPLATE) {
  return vm_screen_adapter_bind_template(args->board, args->widget_id, args->mode, args->slot_n, tail, tail_len);
}

/** @brief The module's operations, in the order of VM_SCREEN_OPERATIONS. */
static const router_op_t k_ops[] = {
    ROUTER_ENTRY_W(VM_SCREEN, OP_BIND),
    ROUTER_ENTRY_W(VM_SCREEN, OP_BIND_TEMPLATE),
};

ROUTER_MODULE(vm_screen_router, k_ops)
ROUTER_MODULE_REGISTER(MODULE_ID_VM_SCREEN, vm_screen_router)
