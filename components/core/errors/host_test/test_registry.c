/**
 * @file test_registry.c
 * @brief The registry of the modules' tag tables (err_tags.c): lookups, and what registration refuses.
 *
 * The registry has no way back: a module registered stays for the rest of the file (one boot). Every test registers
 * modules of its own numbers, so no test depends on another one or on their order.
 */
#include <string.h>

#include "err_internal.h"
#include "errtest.h"

#include "host_test.h"

ERR_MODULE_DEFINE(MODULE_ID_ERRTEST, ERR_ERRTEST_MAP)

/** @brief How many modules are registered: every module number looked up. */
static uint32_t registered_modules(void) {
  uint32_t n = 0;
  for (uint32_t id = 0; id <= 0xFFFF; id++) {
    n += err_module((uint16_t)id) != NULL;
  }
  return n;
}

/* ---- lookups ---------------------------------------------------------------------------------------------------- */

void test_err_module_gives_the_table_a_module_registered(void) {
  const err_module_t* m = err_module(MODULE_ID_ERRTEST);

  TEST_ASSERT_NOT_NULL(m);
  TEST_ASSERT_EQUAL_HEX16(0xF0, m->id);
  TEST_ASSERT_EQUAL_STRING("ERRTEST", m->name); /* MODULE_ID_ without its prefix */
  TEST_ASSERT_EQUAL_UINT16(4, m->count);
}

void test_err_module_of_a_number_no_module_has_is_null(void) {
  TEST_ASSERT_NULL(err_module(0xF1));
  TEST_ASSERT_NULL(err_module(0xFFFF));
}

void test_err_tag_info_gives_the_name_size_and_severity_from_the_map(void) {
  const err_tag_info_t* crit = err_tag_info(ERR_T_CRIT);
  const err_tag_info_t* full = err_tag_info(ERR_T_FULL);

  TEST_ASSERT_NOT_NULL(crit);
  TEST_ASSERT_EQUAL_HEX32(0x00F00003, crit->tag);
  TEST_ASSERT_EQUAL_STRING("ERR_T_CRIT", crit->name);
  TEST_ASSERT_EQUAL_UINT8(2, crit->size); /* { uint16_t b; } */
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_CRITICAL, crit->sev);
  TEST_ASSERT_NOT_NULL(full);
  TEST_ASSERT_EQUAL_UINT8(ERR_DATA_MAX, full->size);
  TEST_ASSERT_EQUAL_UINT8(ERR_SEV_MEDIUM, full->sev);
}

void test_err_tag_info_of_a_code_the_module_lacks_is_null(void) {
  TEST_ASSERT_NULL(err_tag_info(ERR_TAG(MODULE_ID_ERRTEST, 5)));
  TEST_ASSERT_NULL(err_tag_info(ERR_TAG(MODULE_ID_ERRTEST, 0)));
  TEST_ASSERT_NULL(err_tag_info(ERR_T_UNKNOWN)); /* a module no one registered */
}

void test_err_tag_info_reads_no_entry_past_the_tables_count(void) {
  /* Two entries, of which the module counts one: the second must stay unseen. */
  static const err_tag_info_t tags[] = {
      {.tag = ERR_TAG(0x81, 1), .name = "ONE", .size = 0, .sev = ERR_SEV_LOW},
      {.tag = ERR_TAG(0x81, 2), .name = "TWO", .size = 0, .sev = ERR_SEV_HIGH},
  };
  static const err_module_t module = {.id = 0x81, .name = "M81", .tags = tags, .count = 1};
  err__register_module(&module);

  TEST_ASSERT_EQUAL_PTR(&tags[0], err_tag_info(ERR_TAG(0x81, 1)));
  TEST_ASSERT_NULL(err_tag_info(ERR_TAG(0x81, 2)));
}

void test_err_tag_info_finds_every_tag_of_a_table_not_only_the_first(void) {
  static const err_tag_info_t tags[] = {
      {.tag = ERR_TAG(0x82, 1), .name = "ONE", .size = 0, .sev = ERR_SEV_LOW},
      {.tag = ERR_TAG(0x82, 2), .name = "TWO", .size = 1, .sev = ERR_SEV_HIGH},
      {.tag = ERR_TAG(0x82, 7), .name = "SEVEN", .size = 2, .sev = ERR_SEV_MEDIUM},
  };
  static const err_module_t module = {.id = 0x82, .name = "M82", .tags = tags, .count = 3};
  err__register_module(&module);

  TEST_ASSERT_EQUAL_PTR(&tags[0], err_tag_info(ERR_TAG(0x82, 1)));
  TEST_ASSERT_EQUAL_PTR(&tags[1], err_tag_info(ERR_TAG(0x82, 2)));
  TEST_ASSERT_EQUAL_PTR(&tags[2], err_tag_info(ERR_TAG(0x82, 7)));
  TEST_ASSERT_EQUAL_PTR(&module, err_module(0x82));
}

/* ---- what registration refuses ---------------------------------------------------------------------------------- */

void test_err_register_of_no_module_asserts(void) {
  HOST_EXPECT_FAIL("assert(module != NULL)", err__register_module(NULL));
}

void test_err_register_of_a_module_number_taken_asserts_and_keeps_the_first(void) {
  static const err_tag_info_t tags[] = {
      {.tag = ERR_TAG(MODULE_ID_ERRTEST, 1), .name = "OTHER", .size = 0, .sev = ERR_SEV_HIGH},
  };
  static const err_module_t again = {.id = MODULE_ID_ERRTEST, .name = "AGAIN", .tags = tags, .count = 1};
  const err_module_t* first = err_module(MODULE_ID_ERRTEST);

  HOST_EXPECT_FAIL("error module ID registered twice", err__register_module(&again));

  TEST_ASSERT_EQUAL_PTR(first, err_module(MODULE_ID_ERRTEST));
}

void test_err_register_of_a_tag_of_another_module_asserts(void) {
  /* The stray tag is not the first one: every tag is checked. */
  static const err_tag_info_t tags[] = {
      {.tag = ERR_TAG(0x83, 1), .name = "MINE", .size = 0, .sev = ERR_SEV_LOW},
      {.tag = ERR_TAG(0x84, 2), .name = "STRAY", .size = 0, .sev = ERR_SEV_LOW},
  };
  static const err_module_t module = {.id = 0x83, .name = "M83", .tags = tags, .count = 2};

  HOST_EXPECT_FAIL("tag ID outside its module", err__register_module(&module));

  TEST_ASSERT_NULL(err_module(0x83));
}

void test_err_register_of_a_first_tag_of_another_module_asserts(void) {
  static const err_tag_info_t tags[] = {
      {.tag = ERR_TAG(0x86, 1), .name = "STRAY", .size = 0, .sev = ERR_SEV_LOW},
      {.tag = ERR_TAG(0x85, 2), .name = "MINE", .size = 0, .sev = ERR_SEV_LOW},
  };
  static const err_module_t module = {.id = 0x85, .name = "M85", .tags = tags, .count = 2};

  HOST_EXPECT_FAIL("tag ID outside its module", err__register_module(&module));

  TEST_ASSERT_NULL(err_module(0x85));
}

void test_err_register_past_the_last_slot_asserts_and_keeps_the_table_whole(void) {
  static err_module_t extra[CONFIG_ERRORS_MAX_MODULES + 1];
  const uint32_t before = registered_modules();
  TEST_ASSERT_LESS_THAN_UINT32(CONFIG_ERRORS_MAX_MODULES, before);
  const uint32_t room = CONFIG_ERRORS_MAX_MODULES - before;
  for (uint32_t i = 0; i <= room; i++) {
    extra[i] = (err_module_t){.id = (uint16_t)(0xA0 + i), .name = "EXTRA", .tags = NULL, .count = 0};
  }

  for (uint32_t i = 0; i < room; i++) {
    err__register_module(&extra[i]); /* fills every slot left */
  }
  TEST_ASSERT_EQUAL_UINT32(CONFIG_ERRORS_MAX_MODULES, registered_modules());

  HOST_EXPECT_FAIL("more error modules than ERRORS_MAX_MODULES", err__register_module(&extra[room]));

  TEST_ASSERT_EQUAL_UINT32(CONFIG_ERRORS_MAX_MODULES, registered_modules());
  TEST_ASSERT_NULL(err_module((uint16_t)(0xA0 + room)));
  TEST_ASSERT_EQUAL_PTR(&extra[0], err_module(0xA0));
  TEST_ASSERT_NOT_NULL(err_module(MODULE_ID_ERRTEST)); /* the modules before are still there */
}
