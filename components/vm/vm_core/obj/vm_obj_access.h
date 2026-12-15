/**
 * @file vm_obj_access.h
 * @brief Object access and resolution public API: scalar read/write macros, object lookup, tree copy/clone and
 * pointer linking.
 */

#pragma once

#include "vm_obj_access_core.h"
#include "vm_obj_access_internal.h"

/*
 * Object Access & Resolution Layer: public API
 *
 * Types and the resolution fast path live in vm_obj_access_core.h, the engines behind the
 * macros in vm_obj_access_internal.h; both are included here, so consumers include only this.
 *
 * Logic Flow:
 *   1. Target consumer macros (VM_OBJ_SCALAR_GET, VM_OBJ_SET_SCALAR, VM_OBJ_SET_SCALAR_USR)
 *   2. Target C APIs (read, copy, clone, link, publish, and publication)
 */

// --- Target Consumer Macros ---

/** @brief Reads the scalar the accessor `source` points at (its first element) into a typed lvalue, converted. An
 * unresolved accessor, an empty or a non-scalar payload return an error and leave `output` as it was. */
#define VM_OBJ_SCALAR_GET(output, source)                                                \
  ({                                                                                     \
    vm_obj_payload_t __sg_p;                                                             \
    err_h            __sg_e = vm_acc_scalar((source), &__sg_p);                          \
    if (!__sg_e) VM_INTERNAL_LOAD_SCALAR(&(output), (vm_obj_t_e)__sg_p.type, __sg_p.ptr); \
    __sg_e;                                                                              \
  })

/** @brief A block's write of `source` to an object it produces (`obj`, an output), converted to the stored type. */
#define VM_OBJ_SET_SCALAR(source, obj) vm_internal_set_scalar((obj), VM_VAL_OF(source), VM_TYPE_OF(source))

/** @brief A user's write (SET) of `source` through the accessor `acc`: refused for an object that is not mutable or is
 * usr_protected. */
#define VM_OBJ_SET_SCALAR_USR(source, acc) vm_internal_set_scalar_usr((acc), VM_VAL_OF(source), VM_TYPE_OF(source))


// --- Target C APIs (Out-of-Line Subsystem Functions) ---

// Read
/**
 * @brief The object an accessor names; a path ending on a PTR element names the object in that cell.
 * @param[out] target Resolved object handle (NULL on error).
 * @param[in]  source Accessor pointing to the object or pointer slot.
 * @return NULL on success, ERR_NULL_PTR, or accessor resolution error.
 */
MUST_USE err_h vm_obj_get_obj(vm_obj_h* target, const vm_accessor_t* source);

// Copy & Clone
/**
 * @brief Validate the entire destination, then copy without allocating.
 * Failure preserves the destination's values. Requires single-writer
 * execution; overlapping source leaves follow deterministic slot order.
 * @param[in] source Source accessor.
 * @param[in] target Destination accessor.
 * @return NULL on success, or validation/copy error.
 */
MUST_USE err_h vm_obj_copy_content(const vm_accessor_t* source, const vm_accessor_t* target);

/**
 * @brief Validate the entire destination, then copy content directly from `src` to `dst` without allocating.
 * @param[in] src Source object handle.
 * @param[in] dst Destination object handle.
 * @return NULL on success, or validation/copy error.
 */
MUST_USE err_h vm_obj_copy_direct(vm_obj_h src, vm_obj_h dst);

/** @brief Bulk copy content from `source` into `target` (supports both accessors and raw objects). */
#define VM_OBJ_COPY_CONTENT(source, target) \
  _Generic((source),                        \
      vm_obj_h: vm_obj_copy_direct,        \
      default:  vm_obj_copy_content)((source), (target))

/**
 * @brief Do these two trees have the same shape -- same type and element
 * count at every level, and the same wired/unwired slots? True means
 * the storage shapes agree; write permissions are validated separately.
 * Tags are deliberately excluded. Clone reuse uses schema_matches instead.
 * @param[in] a First object tree root.
 * @param[in] b Second object tree root.
 * @return true when shapes match.
 */
bool vm_obj_shape_matches(vm_obj_h a, vm_obj_h b);

/**
 * @brief Storage shape plus tag identity at every node, for Clone reuse.
 * @param[in] a First object tree root.
 * @param[in] b Second object tree root.
 * @return true when shapes and all node tags match.
 */
bool vm_obj_schema_matches(vm_obj_h a, vm_obj_h b);

/**
 * @brief Build a dynamic tree shaped like `src`, values left zero.
 * Owned by nothing until a pointer cell takes it (vm_obj_dyn.h), so
 * link it in the same call or release it. Tags are carried over, since a
 * by-name accessor onto the copy has to keep working.
 * @param[out] out Receives the cloned root dynamic object (NULL on error).
 * @param[in]  src Source object tree root.
 * @return NULL on success, ERR_NULL_PTR, or allocation/depth error.
 */
MUST_USE err_h vm_obj_clone_shape(vm_obj_h* out, vm_obj_h src);

/**
 * @brief Copy `source` into the pointer cell `target` names, building the
 * destination first if its schema (including tags) differs. Fill completes
 * before replacement releases the old tree; failures preserve the old slot.
 * A matching destination is preflighted and refilled in place.
 * @param[in] source Source object accessor.
 * @param[in] target Target pointer-slot accessor.
 * @return NULL on success, or validation/allocation/ownership error.
 */
MUST_USE err_h vm_obj_clone_into(const vm_accessor_t* source, const vm_accessor_t* target);

// Raw data
/**
 * @brief `len` bytes of items `width` bytes each, written from item `start_idx` on, fit `obj` (`id`: what the error
 * names): ERR_VM_LOAD_DATA_RANGE when they are not whole items (`len` in bytes) or run past the end (`len` in items).
 * @param[in] obj       Target object.
 * @param[in] id        Object ID reported in error context.
 * @param[in] start_idx Starting item index.
 * @param[in] len       Byte count to write.
 * @param[in] width     Byte width of each element.
 * @return NULL when in range, or ERR_VM_LOAD_DATA_RANGE.
 */
MUST_USE err_h vm_obj_data_range(vm_obj_h obj, uint16_t id, uint16_t start_idx, uint16_t len, uint8_t width);

// Link
/**
 * @brief Links the object resolved by `child` into the pointer cell resolved by `target`.
 * @param[in] child  Accessor identifying the child object.
 * @param[in] target Accessor identifying the destination pointer cell.
 * @return NULL on success, or permission/type/ownership error.
 */
MUST_USE err_h vm_obj_link(const vm_accessor_t* child, const vm_accessor_t* target);

/**
 * @brief Links `child` directly into slot `index` of pointer object `cell`.
 * @param[in,out] cell  Mutable pointer-array object.
 * @param[in]     index Slot index within `cell`.
 * @param[in]     child Child object to store in the slot.
 * @return NULL on success, ERR_NULL_PTR, or permission/bounds/ownership error.
 */
MUST_USE err_h vm_obj_link_direct(vm_obj_h cell, uint16_t index, vm_obj_h child);
