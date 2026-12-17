/**
 * @file test_badtype0.c
 * @brief A type whose op table has the first registry op (test_badtype.c: the last one): the registry asserts at
 *        CREATE. The assert ends the call with its lock and its frame left: the file holds this one test, and no
 *        teardown.
 */
#include "devtest.h"

void setUp(void) {
}

void tearDown(void) {
}

void test_a_type_whose_table_has_the_first_registry_op_fails_the_assert_at_create(void) {
  const tc_byte_t cfg = {0};

  HOST_EXPECT_FAIL("a registry op in a type's table", err_free(create_raw(3, TBAD0_TYPE_ID, 0, &cfg, sizeof cfg)));
}
