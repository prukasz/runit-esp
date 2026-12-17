/**
 * @file test_badtype.c
 * @brief A type whose op table has a registry op (sys_device.md "A driver"): the registry asserts when CREATE finds it.
 *        The assert ends the call with its lock and its frame left: the file holds this one test, and no teardown.
 */
#include "devtest.h"

void setUp(void) {
}

void tearDown(void) {
}

void test_a_type_whose_table_has_a_registry_op_fails_the_assert_at_create(void) {
  const tc_byte_t cfg = {0};

  HOST_EXPECT_FAIL("a registry op in a type's table", err_free(create_raw(3, TBAD_TYPE_ID, 0, &cfg, sizeof cfg)));
}
