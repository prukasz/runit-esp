/**
 * @file vm_branch_core.h
 * @brief The output drive shared by the flow routers IF and SWITCH.
 */
#pragma once
#include "vm_block_helpers.h"

/*
 * Shared by the flow routers IF and SWITCH: both are enable-driven and stateless, and their outputs act as
 * enable gates for the blocks below. `taken` is set to 1, every other output to 0.
 */

/** @brief No output taken: the block is disabled, a read failed, or the selector is out of range. */
#define VM_BRANCH_NONE 0xFFu

/**
 * @brief Drives a branch block's outputs: output `taken` is set to 1 (its gate open), every other output to 0.
 * @param[in] b     The block
 * @param[in] taken The output to take, or VM_BRANCH_NONE for none
 */
static inline void vm_branch_drive(vm_block_h b, uint8_t taken) {
  for (uint8_t pin = 0; pin < b->cfg.q_cnt; ++pin) {
    vm_block_drive_gate(b, pin, pin == taken);
  }
}
