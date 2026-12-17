/**
 * @file test_chain.c
 * @brief Error chains (errors.md): nodes and their payload, causes, queries, severity, freeing and the pool.
 */
#include <string.h>

#include "err_internal.h"
#include "errtest.h"

#include "host_test.h"

ERR_MODULE_DEFINE(MODULE_ID_ERRTEST, ERR_ERRTEST_MAP)

/* The pool's size: 32 in config/runit.config; the suite's variants build it with other sizes too. */
#define POOL CONFIG_ERRORS_POOL_BLOCKS

void tearDown(void) {
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(POOL, errtest_free_nodes(), "a test left nodes taken");
}

/* ---- nodes ------------------------------------------------------------------------------------------------------ */

void test_err_new_is_a_root_node_with_its_tag_and_payload(void) {
  err_h e = ERR_NEW(ERR_RANGE, .value = -4, .min = 1, .max = 9);

  TEST_ASSERT_EQUAL_HEX32(0x00000005, err_tag(e)); /* ERR_RANGE: module 0, code 5 */
  TEST_ASSERT_NULL(err_cause(e));
  TEST_ASSERT_EQUAL_INT32(-4, ERR_DATA(e, ERR_RANGE)->value);
  TEST_ASSERT_EQUAL_INT32(1, ERR_DATA(e, ERR_RANGE)->min);
  TEST_ASSERT_EQUAL_INT32(9, ERR_DATA(e, ERR_RANGE)->max);
  err_free(e);
}

void test_err_tag_is_the_module_in_the_high_half_and_the_code_in_the_low(void) {
  err_h e = ERR_NEW(ERR_T_LOW, .a = 1);

  TEST_ASSERT_EQUAL_HEX32(0x00F00002, err_tag(e));
  err_free(e);
}

void test_err_new_zeroes_the_payload_a_freed_node_left(void) {
  err_h full[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    full[i] = ERR_NEW(ERR_T_FULL);
    memset((void*)err_data(full[i]), 0xAA, ERR_DATA_MAX); /* every block holds old bytes */
  }
  for (uint32_t i = 0; i < POOL; i++) {
    err_free(full[i]);
  }

  err_h e = ERR_NEW(ERR_T_LOW, .a = 0x5C);

  const uint8_t* data = err_data(e);
  TEST_ASSERT_EQUAL_HEX8(0x5C, data[0]);
  for (uint32_t i = 1; i < ERR_DATA_MAX; i++) {
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0, data[i], "stale byte after the payload");
  }
  err_free(e);
}

void test_err_new_with_a_full_payload_leaves_the_other_nodes_untouched(void) {
  static const uint8_t ones[ERR_DATA_MAX] = {[0 ... ERR_DATA_MAX - 1] = 0xFF};
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_CRIT, .b = (uint16_t)(0x100 + i));
  }

  /* Each block in turn holds a full payload while all the others are taken: no write may go past its block. */
  for (uint32_t k = 0; k < POOL; k++) {
    err_free(held[k]);
    err_h full = ERR__NEW(ERR_T_FULL, ones, sizeof ones, NULL);
    for (uint32_t i = 0; i < POOL; i++) {
      if (i != k) {
        TEST_ASSERT_EQUAL_HEX32(ERR_T_CRIT, err_tag(held[i]));
        TEST_ASSERT_NULL(err_cause(held[i]));
        TEST_ASSERT_EQUAL_HEX16(0x100 + i, ERR_DATA(held[i], ERR_T_CRIT)->b);
      }
    }
    TEST_ASSERT_EQUAL_HEX8_ARRAY(ones, err_data(full), ERR_DATA_MAX);
    err_free(full);
    held[k] = ERR_NEW(ERR_T_CRIT, .b = (uint16_t)(0x100 + k));
  }
  for (uint32_t i = 0; i < POOL; i++) {
    err_free(held[i]);
  }
}

void test_err_new_with_no_data_but_a_length_asserts(void) {
  static err_h e;

  HOST_EXPECT_FAIL("assert(data != NULL || len == 0)", e = ERR__NEW(ERR_T_LOW, NULL, 1, NULL));

  TEST_ASSERT_NULL(e);
}

void test_err_wrap_puts_the_cause_behind_the_new_node(void) {
  err_h root = ERR_NEW(ERR_T_CRIT, .b = 0x1234);

  err_h outer = ERR_WRAP(root, ERR_T_LOW, .a = 7);

  TEST_ASSERT_EQUAL_HEX32(ERR_T_LOW, err_tag(outer));
  TEST_ASSERT_EQUAL_UINT8(7, ERR_DATA(outer, ERR_T_LOW)->a);
  TEST_ASSERT_EQUAL_PTR(root, err_cause(outer));
  TEST_ASSERT_EQUAL_UINT16(0x1234, ERR_DATA(root, ERR_T_CRIT)->b);
  err_free(outer);
}

void test_err_queries_of_no_error_are_empty(void) {
  TEST_ASSERT_EQUAL_HEX32(0, err_tag(NULL));
  TEST_ASSERT_NULL(err_cause(NULL));
  TEST_ASSERT_NULL(err_data(NULL));
  TEST_ASSERT_NULL(err_find(NULL, ERR_T_LOW));
  TEST_ASSERT_EQUAL_HEX32(0, err_root_tag(NULL));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_NONE, err_sev(NULL));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_NONE, err_chain_sev(NULL));
  err_free(NULL);
}

/* ---- queries ---------------------------------------------------------------------------------------------------- */

void test_err_find_gives_the_outermost_node_with_the_tag(void) {
  err_h inner = ERR_NEW(ERR_T_LOW, .a = 1);
  err_h middle = ERR_WRAP(inner, ERR_T_CONTEXT);
  err_h outer = ERR_WRAP(middle, ERR_T_LOW, .a = 2);

  TEST_ASSERT_EQUAL_PTR(outer, err_find(outer, ERR_T_LOW));
  TEST_ASSERT_EQUAL_PTR(middle, err_find(outer, ERR_T_CONTEXT));
  TEST_ASSERT_EQUAL_PTR(inner, err_find(middle, ERR_T_LOW));
  TEST_ASSERT_NULL(err_find(outer, ERR_T_CRIT));
  err_free(outer);
}

void test_err_root_tag_is_the_tag_of_the_deepest_node(void) {
  err_h chain = ERR_WRAP(ERR_WRAP(ERR_NEW(ERR_T_CRIT, .b = 1), ERR_T_CONTEXT), ERR_T_LOW, .a = 1);

  TEST_ASSERT_EQUAL_HEX32(ERR_T_CRIT, err_root_tag(chain));
  TEST_ASSERT_EQUAL_HEX32(ERR_T_CRIT, err_root_tag(err_find(chain, ERR_T_CRIT))); /* a single node is its own root */
  err_free(chain);
}

void test_err_drop_frees_a_chain_whose_root_cause_is_the_tag(void) {
  err_h err = ERR_WRAP(ERR_NEW(ERR_T_LOW, .a = 1), ERR_T_CONTEXT);

  TEST_ASSERT_TRUE(err_drop(&err, ERR_T_LOW));

  TEST_ASSERT_NULL(err);
  TEST_ASSERT_EQUAL_UINT32(POOL, errtest_free_nodes());
}

void test_err_drop_keeps_a_chain_that_has_the_tag_only_outside_its_root(void) {
  err_h root = ERR_NEW(ERR_T_CRIT, .b = 1);
  err_h err = ERR_WRAP(root, ERR_T_LOW, .a = 1);
  err_h before = err;

  TEST_ASSERT_FALSE(err_drop(&err, ERR_T_LOW));

  TEST_ASSERT_EQUAL_PTR(before, err);
  TEST_ASSERT_EQUAL_PTR(root, err_cause(err));
  TEST_ASSERT_EQUAL_UINT32(POOL - 2, errtest_free_nodes());
  err_free(err);
}

void test_err_drop_of_no_error_is_false(void) {
  err_h err = NULL;

  TEST_ASSERT_FALSE(err_drop(&err, ERR_T_LOW));

  TEST_ASSERT_NULL(err);
}

void test_err_queries_reach_the_root_of_the_longest_chain(void) {
  /* The longest chain: every block of the pool wrapped around the pool-empty node (ERR_CHAIN_MAX nodes). */
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_CONTEXT);
  }
  err_h chain = ERR_NEW(ERR_T_CONTEXT); /* the pool-empty node: low */
  for (uint32_t i = 0; i < POOL; i++) {
    err_free(held[i]);
  }
  for (uint32_t i = 0; i < POOL; i++) {
    chain = ERR_WRAP(chain, ERR_T_CONTEXT); /* no severity */
  }
  TEST_ASSERT_EQUAL_UINT32(0, errtest_free_nodes());

  TEST_ASSERT_EQUAL_HEX32(0x00000001, err_root_tag(chain)); /* ERR_POOL_EMPTY */
  TEST_ASSERT_NOT_NULL(err_find(chain, ERR_POOL_EMPTY));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_LOW, err_chain_sev(chain));
  err_free(chain);
}

/* ---- severity --------------------------------------------------------------------------------------------------- */

void test_err_sev_is_the_severity_of_the_tag_in_its_map(void) {
  err_h low = ERR_NEW(ERR_T_LOW, .a = 1);
  err_h crit = ERR_NEW(ERR_T_CRIT, .b = 1);
  err_h full = ERR_NEW(ERR_FULL, .max = 3);
  err_h context = ERR_NEW(ERR_T_CONTEXT);

  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_LOW, err_sev(low));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_CRITICAL, err_sev(crit));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_MEDIUM, err_sev(full)); /* a core tag (core_errors.h) */
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_NONE, err_sev(context));
  err_free(low);
  err_free(crit);
  err_free(full);
  err_free(context);
}

void test_err_sev_of_a_tag_no_module_registered_is_none(void) {
  err_h e = ERR__NEW(ERR_T_UNKNOWN, NULL, 0, NULL);

  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_NONE, err_sev(e));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_NONE, err_chain_sev(e));
  err_free(e);
}

void test_err_chain_sev_is_the_highest_severity_of_its_nodes(void) {
  err_h chain = ERR_WRAP(ERR_WRAP(ERR_WRAP(ERR_NEW(ERR_T_LOW, .a = 1), ERR_T_CRIT, .b = 1), ERR_T_LOW, .a = 2),
                         ERR_T_CONTEXT);

  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_CRITICAL, err_chain_sev(chain)); /* the critical node is in the middle */
  err_free(chain);
}

void test_err_wrapping_never_lowers_the_severity_of_the_cause(void) {
  err_h cause = ERR_NEW(ERR_FULL, .max = 1); /* medium */

  err_h chain = ERR_WRAP(ERR_WRAP(cause, ERR_T_LOW, .a = 1), ERR_T_CONTEXT);

  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_MEDIUM, err_chain_sev(chain));
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_NONE, err_sev(chain)); /* the outer node has none of its own */
  err_free(chain);
}

/* ---- the pool --------------------------------------------------------------------------------------------------- */

void test_err_free_gives_every_node_of_the_chain_back(void) {
  err_h chain = ERR_WRAP(ERR_WRAP(ERR_NEW(ERR_T_LOW, .a = 1), ERR_T_CONTEXT), ERR_T_CRIT, .b = 2);
  TEST_ASSERT_EQUAL_UINT32(POOL - 3, errtest_free_nodes());

  err_free(chain);

  TEST_ASSERT_EQUAL_UINT32(POOL, errtest_free_nodes());
}

void test_err_new_with_the_pool_empty_gives_the_shared_pool_empty_node(void) {
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_LOW, .a = 1);
  }

  err_h a = ERR_NEW(ERR_T_CRIT, .b = 1);
  err_h b = ERR_NEW(ERR_T_LOW, .a = 2);

  TEST_ASSERT_NOT_NULL(a); /* never success */
  TEST_ASSERT_EQUAL_HEX32(0x00000001, err_tag(a)); /* ERR_POOL_EMPTY */
  TEST_ASSERT_EQUAL_PTR(a, b);
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_LOW, err_sev(a));
  err_free(a); /* the shared node is never given to the pool */
  err_free(b);
  for (uint32_t i = 0; i < POOL; i++) {
    err_free(held[i]);
  }
}

void test_err_wrap_with_the_pool_empty_keeps_the_cause_unchanged(void) {
  err_h held[POOL - 1];
  for (uint32_t i = 0; i < POOL - 1; i++) {
    held[i] = ERR_NEW(ERR_T_LOW, .a = 1);
  }
  err_h cause = ERR_NEW(ERR_T_CRIT, .b = 9); /* the last block */

  err_h wrapped = ERR_WRAP(cause, ERR_T_LOW, .a = 3);

  TEST_ASSERT_EQUAL_PTR(cause, wrapped);
  TEST_ASSERT_NULL(err_cause(wrapped));
  TEST_ASSERT_EQUAL_UINT16(9, ERR_DATA(wrapped, ERR_T_CRIT)->b);
  err_free(wrapped);
  for (uint32_t i = 0; i < POOL - 1; i++) {
    err_free(held[i]);
  }
}

void test_err_pool_empty_node_wrapped_once_room_is_back_stays_in_the_chain(void) {
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_LOW, .a = 1);
  }
  err_h empty = ERR_NEW(ERR_T_CRIT, .b = 1);
  err_free(held[0]);

  err_h chain = ERR_WRAP(empty, ERR_T_CONTEXT);

  TEST_ASSERT_EQUAL_HEX32(ERR_T_CONTEXT, err_tag(chain));
  TEST_ASSERT_EQUAL_HEX32(0x00000001, err_root_tag(chain));
  err_free(chain); /* frees the context node, leaves the shared one */
  for (uint32_t i = 1; i < POOL; i++) {
    err_free(held[i]);
  }
  TEST_ASSERT_EQUAL_UINT32(POOL, errtest_free_nodes());
  TEST_ASSERT_EQUAL_HEX32(0x00000001, err_tag(empty)); /* still the shared node, untouched */
}

void test_err_free_of_a_node_twice_asserts(void) {
  err_h e = ERR_NEW(ERR_T_LOW, .a = 1);
  err_free(e);

  HOST_EXPECT_FAIL("error pool double free", err_free(e));
}

void test_err_free_of_memory_not_from_the_pool_asserts(void) {
  static uint32_t not_a_node[16] __attribute__((aligned(8)));

  HOST_EXPECT_FAIL("not an error pool block", err_free((err_h)not_a_node));
}

void test_err_pool_free_of_a_pointer_inside_a_block_asserts(void) {
  err_h e = ERR_NEW(ERR_T_LOW, .a = 1);

  HOST_EXPECT_FAIL("not an error pool block", err_pool_free((err_h)(void*)((uint8_t*)e + 4)));

  err_free(e); /* the block is still out: the bad pointer freed nothing */
}

/** @brief The address right after the last block of the pool, from every block of it. */
static err_h end_of_pool(const err_h* blocks) {
  uintptr_t last = 0;
  for (uint32_t i = 0; i < POOL; i++) {
    last = (uintptr_t)blocks[i] > last ? (uintptr_t)blocks[i] : last;
  }
  return (err_h)(last + CONFIG_ERRORS_POOL_BLOCK_SIZE);
}

void test_err_pool_free_of_the_end_of_the_pool_asserts(void) {
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_LOW, .a = 1);
  }

  HOST_EXPECT_FAIL("not an error pool block", err_pool_free(end_of_pool(held)));

  for (uint32_t i = 0; i < POOL; i++) {
    err_free(held[i]);
  }
}

void test_err_new_with_a_payload_longer_than_a_node_holds_asserts(void) {
  static const uint8_t data[ERR_DATA_MAX + 1] = {0};

  static err_h e;

  HOST_EXPECT_FAIL("error data longer than ERR_DATA_MAX", e = ERR__NEW(ERR_T_FULL, data, sizeof data, NULL));

  TEST_ASSERT_NULL(e); /* it stopped before a node was made (tearDown: the pool is whole) */
}
