/**
 * @file test_record.c
 * @brief The error record (errors.md "Error record"): a chain and its command as bytes, what is cut when the buffer
 *        is small, and a record parsed back into a chain.
 */
#include <stdlib.h>
#include <string.h>

#include "board_time.h"
#include "err_record.h"
#include "errtest.h"

#include "host_freertos.h"
#include "host_test.h"

ERR_MODULE_DEFINE(MODULE_ID_ERRTEST, ERR_ERRTEST_MAP)

#define POOL CONFIG_ERRORS_POOL_BLOCKS

/** @brief The clock every test sets first, and its little-endian bytes in a record. */
#define CLOCK_MS 0x0102030405060708ull
#define STAMP    0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01

/** @brief A record buffer, bigger than any record of a test: the most nodes a count holds, 127, of 5 bytes. */
static uint8_t buf[1024];

void setUp(void) {
  memset(buf, 0xEE, sizeof buf);
  board_time_set(CLOCK_MS);
}

void tearDown(void) {
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(POOL, errtest_free_nodes(), "a test left nodes taken");
}

/** @brief The chain the tests record: ERR_T_LOW {a = 7} outermost, its cause ERR_T_CRIT {b = 0x1234}. */
static err_h two_nodes(void) {
  return ERR_WRAP(ERR_NEW(ERR_T_CRIT, .b = 0x1234), ERR_T_LOW, .a = 7);
}

/** @brief The nodes of two_nodes() in a record, outermost first: [tag u32 LE][len][payload] each. */
#define NODES_OF_TWO 0x02, 0x00, 0xF0, 0x00, 0x01, 0x07, 0x03, 0x00, 0xF0, 0x00, 0x02, 0x34, 0x12
/** @brief The chain of two_nodes() in a record: the count, then the nodes. */
#define TWO_NODES 0x02, NODES_OF_TWO

/* ---- the record of an internal error ---------------------------------------------------------------------------- */

void test_err_record_is_the_source_the_stamp_and_the_nodes_outermost_first(void) {
  static const uint8_t want[] = {0x00, STAMP, TWO_NODES};
  err_h chain = two_nodes();

  const uint32_t n = err_record(chain, buf, sizeof buf);

  TEST_ASSERT_EQUAL_UINT32(sizeof want, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  TEST_ASSERT_EQUAL_HEX8(0xEE, buf[n]); /* nothing written past the record */
  err_free(chain);
}

void test_err_record_stamp_is_the_clock_at_the_time_of_the_record(void) {
  err_h chain = ERR_NEW(ERR_T_CONTEXT);
  host_ms(250);

  err_record(chain, buf, sizeof buf);

  uint64_t stamp;
  memcpy(&stamp, buf + 1, sizeof stamp);
  TEST_ASSERT_EQUAL_HEX64(CLOCK_MS + 250, stamp);
  err_free(chain);
}

void test_err_record_of_a_tag_with_no_payload_has_length_0(void) {
  static const uint8_t want[] = {0x00, STAMP, 0x01, 0x01, 0x00, 0xF0, 0x00, 0x00};
  err_h chain = ERR_NEW(ERR_T_CONTEXT);

  TEST_ASSERT_EQUAL_UINT32(sizeof want, err_record(chain, buf, sizeof buf));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  err_free(chain);
}

void test_err_record_of_a_tag_no_module_registered_has_no_payload(void) {
  static const uint8_t data[] = {0xAA, 0xBB, 0xCC};
  static const uint8_t want[] = {0x00, STAMP, 0x01, 0x07, 0x00, 0xF1, 0x00, 0x00};
  err_h chain = ERR__NEW(ERR_T_UNKNOWN, data, sizeof data, NULL);

  TEST_ASSERT_EQUAL_UINT32(sizeof want, err_record(chain, buf, sizeof buf));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  err_free(chain);
}

void test_err_record_of_no_error_has_no_nodes(void) {
  static const uint8_t want[] = {0x00, STAMP, 0x00};

  TEST_ASSERT_EQUAL_UINT32(sizeof want, err_record(NULL, buf, sizeof buf));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
}

void test_err_record_holds_the_longest_chain_up_to_the_127_nodes_a_count_says(void) {
  /* Every block of the pool around the pool-empty node: ERR_CHAIN_MAX nodes of 5 bytes each. A pool of 127 blocks or
   * more makes it longer than a count holds: the 127 outermost are kept, the count cut. */
  const bool cut = POOL + 1 > 127;
  const uint32_t nodes = cut ? 127 : POOL + 1;
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_CONTEXT);
  }
  err_h chain = ERR_NEW(ERR_T_CONTEXT); /* the pool-empty node */
  for (uint32_t i = 0; i < POOL; i++) {
    err_free(held[i]);
  }
  for (uint32_t i = 0; i < POOL; i++) {
    chain = ERR_WRAP(chain, ERR_T_CONTEXT);
  }

  const uint32_t n = err_record(chain, buf, sizeof buf);

  TEST_ASSERT_EQUAL_UINT32(10 + nodes * 5, n);
  TEST_ASSERT_EQUAL_HEX8(nodes | (cut ? 0x80 : 0x00), buf[9]);
  static const uint8_t root[] = {0x01, 0x00, 0x00, 0x00, 0x00};    /* ERR_POOL_EMPTY, no payload */
  static const uint8_t context[] = {0x01, 0x00, 0xF0, 0x00, 0x00}; /* ERR_T_CONTEXT */
  TEST_ASSERT_EQUAL_HEX8_ARRAY(cut ? context : root, buf + n - 5, 5); /* the last node */
  err_free(chain);
}

/* ---- the record of a command ------------------------------------------------------------------------------------ */

void test_err_record_cmd_has_the_senders_header_and_request_before_the_chain(void) {
  static const uint8_t req[] = {0x10, 0x20, 0x30};
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 0xBEEF, .src = 0x42, .flags = 0x05};
  static const uint8_t want[] = {0x01, STAMP, 0x42, 0xEF, 0xBE, 0x05, 0x03, 0x10, 0x20, 0x30, TWO_NODES};
  err_h chain = two_nodes();

  const uint32_t n = err_record_cmd(&cmd, chain, buf, sizeof buf);

  TEST_ASSERT_EQUAL_UINT32(sizeof want, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  err_free(chain);
}

void test_err_record_cmd_with_no_command_is_the_record_of_an_internal_error(void) {
  static const uint8_t want[] = {0x00, STAMP, TWO_NODES};
  err_h chain = two_nodes();

  TEST_ASSERT_EQUAL_UINT32(sizeof want, err_record_cmd(NULL, chain, buf, sizeof buf));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  err_free(chain);
}

void test_err_record_cmd_copies_a_request_of_one_byte(void) {
  static const uint8_t req[] = {0x5A};
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 1, .src = 2, .flags = 0};
  static const uint8_t want[] = {0x01, STAMP, 0x02, 0x01, 0x00, 0x00, 0x01, 0x5A, 0x00};

  TEST_ASSERT_EQUAL_UINT32(sizeof want, err_record_cmd(&cmd, NULL, buf, sizeof buf));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
}

void test_err_record_cmd_keeps_a_request_of_the_longest_length_whole(void) {
  static uint8_t req[CONFIG_ERRORS_RECORD_REQ_MAX];
  for (uint32_t i = 0; i < sizeof req; i++) {
    req[i] = (uint8_t)(i + 1);
  }
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 1, .src = 2, .flags = 0};

  const uint32_t n = err_record_cmd(&cmd, NULL, buf, sizeof buf);

  TEST_ASSERT_EQUAL_UINT32(14 + sizeof req + 1, n);
  TEST_ASSERT_EQUAL_HEX8(CONFIG_ERRORS_RECORD_REQ_MAX, buf[13]); /* no cut bit */
  TEST_ASSERT_EQUAL_HEX8_ARRAY(req, buf + 14, sizeof req);
  TEST_ASSERT_EQUAL_HEX8(0x00, buf[14 + sizeof req]); /* the chain: no nodes */
}

void test_err_record_cmd_cuts_a_longer_request_and_marks_it(void) {
  static uint8_t req[CONFIG_ERRORS_RECORD_REQ_MAX + 9];
  for (uint32_t i = 0; i < sizeof req; i++) {
    req[i] = (uint8_t)(0x80 + i);
  }
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 1, .src = 2, .flags = 0};
  err_h chain = ERR_NEW(ERR_T_CONTEXT);

  const uint32_t n = err_record_cmd(&cmd, chain, buf, sizeof buf);

  TEST_ASSERT_EQUAL_HEX8(0x80 | CONFIG_ERRORS_RECORD_REQ_MAX, buf[13]);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(req, buf + 14, CONFIG_ERRORS_RECORD_REQ_MAX); /* its first bytes */
  TEST_ASSERT_EQUAL_HEX8(0x01, buf[14 + CONFIG_ERRORS_RECORD_REQ_MAX]); /* the chain follows the cut request */
  TEST_ASSERT_EQUAL_UINT32(14 + CONFIG_ERRORS_RECORD_REQ_MAX + 1 + 5, n);
  err_free(chain);
}

void test_err_record_cmd_cuts_the_request_to_the_room_a_small_buffer_has(void) {
  static const uint8_t req[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 1, .src = 2, .flags = 0};
  /* 14 bytes of header, 4 of request, 1 for the chain's count. */
  static const uint8_t want[] = {0x01, STAMP, 0x02, 0x01, 0x00, 0x00, 0x84, 1, 2, 3, 4, 0x80};
  err_h chain = ERR_NEW(ERR_T_CONTEXT);

  const uint32_t n = err_record_cmd(&cmd, chain, buf, 19);

  TEST_ASSERT_EQUAL_UINT32(sizeof want, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want); /* the node had no room: the count is cut */
  TEST_ASSERT_EQUAL_HEX8(0xEE, buf[19]);
  err_free(chain);
}

/* ---- a small buffer --------------------------------------------------------------------------------------------- */

void test_err_record_with_room_for_exactly_the_record_cuts_nothing(void) {
  err_h chain = two_nodes();

  const uint32_t n = err_record(chain, buf, 10 + 6 + 7);

  TEST_ASSERT_EQUAL_UINT32(23, n);
  TEST_ASSERT_EQUAL_HEX8(0x02, buf[9]);
  err_free(chain);
}

void test_err_record_leaves_out_the_nodes_that_do_not_fit_and_marks_the_count(void) {
  static const uint8_t want[] = {0x00, STAMP, 0x81, 0x02, 0x00, 0xF0, 0x00, 0x01, 0x07};
  err_h chain = two_nodes();

  const uint32_t n = err_record(chain, buf, 22); /* one byte short of the root cause */

  TEST_ASSERT_EQUAL_UINT32(sizeof want, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  TEST_ASSERT_EQUAL_HEX8(0xEE, buf[n]);
  err_free(chain);
}

void test_err_record_with_room_for_the_header_only_has_a_cut_empty_chain(void) {
  static const uint8_t want[] = {0x00, STAMP, 0x80};
  err_h chain = two_nodes();

  TEST_ASSERT_EQUAL_UINT32(sizeof want, err_record(chain, buf, 10));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, buf, sizeof want);
  err_free(chain);
}

void test_err_record_without_room_for_the_header_writes_nothing(void) {
  static const uint8_t req[] = {1};
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 1, .src = 2, .flags = 0};
  err_h chain = two_nodes();

  TEST_ASSERT_EQUAL_UINT32(0, err_record(chain, buf, 9));
  TEST_ASSERT_EQUAL_UINT32(0, err_record(chain, NULL, sizeof buf));
  TEST_ASSERT_EQUAL_UINT32(0, err_record_cmd(&cmd, chain, buf, 14));
  TEST_ASSERT_EQUAL_UINT32(15, err_record_cmd(&cmd, chain, buf, 15)); /* the header and the count, no request */

  TEST_ASSERT_EQUAL_HEX8(0x80, buf[13]); /* the request: cut to nothing */
  TEST_ASSERT_EQUAL_HEX8(0x80, buf[14]); /* the chain: cut to nothing */
  TEST_ASSERT_EQUAL_HEX8(0xEE, buf[15]);
  err_free(chain);
}

/* ---- parsing ---------------------------------------------------------------------------------------------------- */

void test_err_record_parse_gives_the_chain_back_outermost_first(void) {
  static const uint8_t record[] = {0x00, STAMP, TWO_NODES};
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX32(ERR_T_LOW, err_tag(chain));
  TEST_ASSERT_EQUAL_UINT8(7, ERR_DATA(chain, ERR_T_LOW)->a);
  err_h root = err_cause(chain);
  TEST_ASSERT_EQUAL_HEX32(ERR_T_CRIT, err_tag(root));
  TEST_ASSERT_EQUAL_HEX16(0x1234, ERR_DATA(root, ERR_T_CRIT)->b);
  TEST_ASSERT_NULL(err_cause(root));
  err_free(chain);
}

void test_err_record_parse_skips_the_command_header_and_request(void) {
  static const uint8_t record[] = {0x01, STAMP, 0x42, 0xEF, 0xBE, 0x05, 0x03, 0x03, 0x02, 0x00, TWO_NODES};
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX32(ERR_T_LOW, err_tag(chain));
  TEST_ASSERT_EQUAL_HEX32(ERR_T_CRIT, err_root_tag(chain));
  err_free(chain);
}

void test_err_record_parse_skips_a_cut_request_by_its_length_without_the_cut_bit(void) {
  static const uint8_t record[] = {0x01, STAMP, 0x42, 0xEF, 0xBE, 0x05, 0x82, 0x01, 0x01, 0x01, 0x01, 0x00, 0xF0,
                                   0x00, 0x00};
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX32(ERR_T_CONTEXT, err_tag(chain));
  TEST_ASSERT_NULL(err_cause(chain));
  err_free(chain);
}

void test_err_record_parse_reads_a_cut_chain_by_its_count_without_the_cut_bit(void) {
  static const uint8_t record[] = {0x00, STAMP, 0x81, 0x02, 0x00, 0xF0, 0x00, 0x01, 0x07};
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX32(ERR_T_LOW, err_tag(chain));
  TEST_ASSERT_NULL(err_cause(chain));
  err_free(chain);
}

void test_err_record_parse_of_no_nodes_is_no_chain(void) {
  static const uint8_t record[] = {0x00, STAMP, 0x00};
  err_h chain = (err_h)(void*)buf; /* overwritten */

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_NULL(chain);
}

void test_err_record_parse_keeps_the_payload_of_a_tag_it_does_not_know(void) {
  static const uint8_t record[] = {0x00, STAMP, 0x01, 0x07, 0x00, 0xF1, 0x00, 0x03, 0xAA, 0xBB, 0xCC};
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX32(0x00F10007, err_tag(chain));
  uint8_t want[ERR_DATA_MAX] = {0xAA, 0xBB, 0xCC}; /* the rest zero */
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, err_data(chain), ERR_DATA_MAX);
  err_free(chain);
}

void test_err_record_parse_cuts_a_payload_longer_than_a_node_holds(void) {
  static uint8_t record[10 + 5 + ERR_DATA_MAX + 3] = {0x00, STAMP, 0x01, 0x07, 0x00, 0xF1, 0x00, ERR_DATA_MAX + 3};
  for (uint32_t i = 0; i < ERR_DATA_MAX + 3; i++) {
    record[15 + i] = (uint8_t)(0x40 + i);
  }
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX8_ARRAY(record + 15, err_data(chain), ERR_DATA_MAX);
  err_free(chain);
}

/**
 * @brief Asserts that every cut of a record, its first 0 to len - 1 bytes, is ERR_RECORD_CUT with the cut's length and
 * no chain. Each cut is parsed twice: followed by zeros, which would read as a whole record (a count of no nodes, an
 * empty request) if the parse looked past the cut; and as an exact copy on the heap, where AddressSanitizer (--sanitize)
 * sees a read past it.
 */
static void assert_every_cut_is_record_cut(const uint8_t* record, uint32_t len) {
  for (uint32_t cut = 0; cut < len; cut++) {
    memset(buf, 0, sizeof buf);
    memcpy(buf, record, cut);
    uint8_t* exact = malloc(cut > 0 ? cut : 1);
    TEST_ASSERT_NOT_NULL(exact);
    memcpy(exact, record, cut);
    const uint8_t* const inputs[] = {buf, exact};
    for (uint32_t k = 0; k < 2; k++) {
      err_h chain = (err_h)(void*)buf;
      err_h e = err_record_parse(inputs[k], cut, &chain);

      TEST_ASSERT_EQUAL_HEX32_MESSAGE(ERR_RECORD_CUT, err_tag(e), "a cut record parsed");
      TEST_ASSERT_EQUAL_UINT16(cut, ERR_DATA(e, ERR_RECORD_CUT)->len);
      TEST_ASSERT_NULL(chain);
      err_free(e);
    }
    free(exact);
  }
}

void test_err_record_parse_of_every_cut_internal_record_is_record_cut(void) {
  static const uint8_t record[] = {0x00, STAMP, TWO_NODES};

  assert_every_cut_is_record_cut(record, sizeof record);
}

void test_err_record_parse_of_every_cut_command_record_is_record_cut(void) {
  static const uint8_t record[] = {0x01, STAMP, 0x42, 0xEF, 0xBE, 0x05, 0x03, 0x03, 0x02, 0x00, TWO_NODES};

  assert_every_cut_is_record_cut(record, sizeof record);
}

void test_err_record_parse_of_every_cut_command_record_with_no_request_is_record_cut(void) {
  static const uint8_t record[] = {0x01, STAMP, 0x42, 0xEF, 0xBE, 0x05, 0x00, 0x01, 0x01, 0x00, 0xF0, 0x00, 0x00};

  assert_every_cut_is_record_cut(record, sizeof record);
}

void test_err_record_parse_of_the_most_nodes_a_count_says_keeps_the_innermost_the_pool_holds(void) {
  /* 127 nodes of tags no module registered, node i of code i: the parse builds from the root out. */
  uint32_t n = 0;
  buf[n++] = ERR_RECORD_SRC_INTERNAL;
  memset(buf + n, 0, ERR_RECORD_STAMP_BYTES);
  n += ERR_RECORD_STAMP_BYTES;
  buf[n++] = 127;
  for (uint32_t i = 0; i < 127; i++) {
    const uint32_t tag = ERR_TAG(0xF1, i);
    memcpy(buf + n, &tag, sizeof tag);
    n += sizeof tag;
    buf[n++] = 0;
  }
  const uint32_t kept = POOL < 127 ? POOL : 127;
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(buf, n, &chain));

  uint32_t len = 0;
  for (err_h e = chain; e != NULL; e = err_cause(e)) {
    TEST_ASSERT_EQUAL_HEX32(ERR_TAG(0xF1, 127 - kept + len), err_tag(e));
    len++;
  }
  TEST_ASSERT_EQUAL_UINT32(kept, len);
  err_free(chain);
}

void test_err_record_parse_without_a_place_for_the_chain_is_null_ptr(void) {
  static const uint8_t record[] = {0x00, STAMP, 0x00};
  err_h chain = (err_h)(void*)buf;

  err_h no_chain = err_record_parse(record, sizeof record, NULL);
  err_h no_data = err_record_parse(NULL, 4, &chain);

  TEST_ASSERT_EQUAL_HEX32(ERR_NULL_PTR, err_tag(no_chain));
  TEST_ASSERT_EQUAL_HEX32(ERR_NULL_PTR, err_tag(no_data));
  err_free(no_chain);
  err_free(no_data);
}

void test_err_record_parse_of_no_bytes_is_record_cut(void) {
  err_h chain = (err_h)(void*)buf;

  err_h e = err_record_parse(NULL, 0, &chain);

  TEST_ASSERT_EQUAL_HEX32(ERR_RECORD_CUT, err_tag(e));
  TEST_ASSERT_EQUAL_UINT16(0, ERR_DATA(e, ERR_RECORD_CUT)->len);
  TEST_ASSERT_NULL(chain);
  err_free(e);
}

void test_err_record_parse_with_the_pool_short_keeps_the_root_cause(void) {
  /* Three nodes, room for one: the root cause is the one kept. */
  static const uint8_t record[] = {0x00, STAMP, 0x03, 0x01, 0x00, 0xF0, 0x00, 0x00, NODES_OF_TWO};
  err_h held[POOL - 1];
  for (uint32_t i = 0; i < POOL - 1; i++) {
    held[i] = ERR_NEW(ERR_T_CONTEXT);
  }
  err_h chain = NULL;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_EQUAL_HEX32(ERR_T_CRIT, err_tag(chain));
  TEST_ASSERT_NULL(err_cause(chain));
  err_free(chain);
  for (uint32_t i = 0; i < POOL - 1; i++) {
    err_free(held[i]);
  }
}

void test_err_record_parse_with_the_pool_empty_is_no_chain(void) {
  static const uint8_t record[] = {0x00, STAMP, TWO_NODES};
  err_h held[POOL];
  for (uint32_t i = 0; i < POOL; i++) {
    held[i] = ERR_NEW(ERR_T_CONTEXT);
  }
  err_h chain = (err_h)(void*)buf;

  TEST_ASSERT_NULL(err_record_parse(record, sizeof record, &chain));

  TEST_ASSERT_NULL(chain); /* not the pool-empty node: it is not the record's */
  for (uint32_t i = 0; i < POOL; i++) {
    err_free(held[i]);
  }
}

void test_err_record_parse_of_a_record_gives_the_same_record_again(void) {
  static const uint8_t req[] = {9, 8, 7};
  const cmd_req_t cmd = {.req = req, .req_len = sizeof req, .seq = 7, .src = 3, .flags = 1};
  err_h chain = ERR_WRAP(ERR_WRAP(ERR_NEW(ERR_RANGE, .value = -3, .min = 0, .max = 100), ERR_T_CONTEXT), ERR_FULL,
                         .max = 0x0BAD);
  const uint32_t n = err_record_cmd(&cmd, chain, buf, sizeof buf);
  err_free(chain);
  err_h parsed = NULL;
  TEST_ASSERT_NULL(err_record_parse(buf, n, &parsed));

  static uint8_t again[sizeof buf];
  const uint32_t m = err_record_cmd(&cmd, parsed, again, sizeof again);

  TEST_ASSERT_EQUAL_UINT32(n, m);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(buf, again, n);
  err_free(parsed);
}
