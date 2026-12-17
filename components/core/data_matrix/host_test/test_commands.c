/**
 * @file test_commands.c
 * @brief The data matrix's commands through the router (data_matrix_router.h): CONNECT and DISCONNECT as writes of a
 *        link, LIST as a read of the links, and the sides of each.
 */
#include "data_matrix_router.h"
#include "dmtest.h"
#include "router.h"

static uint8_t s_buf[64];
static cmd_out_t s_out;

void setUp(void) {
  dm_setup();
  memset(s_buf, 0xAB, sizeof s_buf);
  s_out = (cmd_out_t){.data = s_buf, .cap = sizeof s_buf, .len = 7};
}

void tearDown(void) {
  dm_teardown();
}

/** @brief Routes the bytes from the root. */
static err_h route(const uint8_t* frame, uint32_t len) {
  return router_route((cmd_in_t){.data = frame, .len = len}, &s_out);
}

/** @brief Asserts the chain the router builds around an op's own error (key, op, then the error) and frees it. */
static void assert_op_error(uint32_t tag, err_h e) {
  TEST_ASSERT_NOT_NULL_MESSAGE(e, "no error");
  TEST_ASSERT_EQUAL_HEX32(ERR_ROUTER_KEY, err_tag(e));
  TEST_ASSERT_EQUAL_HEX8(MODULE_ID_DATA_MATRIX, ERR_DATA(e, ERR_ROUTER_KEY)->key);
  err_h op = err_cause(e);
  TEST_ASSERT_EQUAL_HEX32(ERR_ROUTER_OP, err_tag(op));
  err_h cause = err_cause(op);
  TEST_ASSERT_NOT_NULL(cause);
  TEST_ASSERT_EQUAL_HEX32(tag, err_tag(cause));
  TEST_ASSERT_NULL(err_cause(cause));
  err_free(e);
}

void test_commands_are_under_the_key_0x23(void) {
  TEST_ASSERT_EQUAL_HEX8(0x23, MODULE_ID_DATA_MATRIX);
}

void test_commands_connect_links_from_and_to_given_little_endian(void) {
  reg_as(0, 0x8123);
  reg_as(1, 0x0105);
  static const uint8_t frame[] = {0x23, CMD_DIR_WRITE, 0x01, 0x23, 0x81, 0x05, 0x01};

  TEST_ASSERT_NULL(route(frame, sizeof frame));

  data_matrix_link_t got;
  TEST_ASSERT_EQUAL_UINT32(1, data_matrix_links(&got, 1));
  TEST_ASSERT_EQUAL_HEX16(0x8123, got.from);
  TEST_ASSERT_EQUAL_HEX16(0x0105, got.to);
  TEST_ASSERT_EQUAL_UINT32(0, s_out.len);
}

void test_commands_connect_refused_by_the_switch_is_its_error_under_the_op(void) {
  reg_as(0, 0x0101);
  static const uint8_t unknown_to[] = {0x23, CMD_DIR_WRITE, 0x01, 0x01, 0x01, 0x02, 0x01};

  assert_op_error(ERR_BAD_ARG, route(unknown_to, sizeof unknown_to));

  TEST_ASSERT_EQUAL_UINT32(0, data_matrix_links(NULL, 0));
}

void test_commands_disconnect_removes_the_link_given(void) {
  reg(0);
  reg(1);
  reg(2);
  link_ok(pid(0), pid(1));
  link_ok(pid(0), pid(2));
  static const uint8_t frame[] = {0x23, CMD_DIR_WRITE, 0x02, 0x00, 0x01, 0x01, 0x01};

  TEST_ASSERT_NULL(route(frame, sizeof frame));

  data_matrix_link_t got[2];
  TEST_ASSERT_EQUAL_UINT32(1, data_matrix_links(got, 2));
  TEST_ASSERT_EQUAL_HEX16(pid(2), got[0].to);
}

void test_commands_list_answers_the_count_then_each_link(void) {
  reg_as(0, 0x0123);
  reg_as(1, 0x8045);
  link_ok(0x0123, 0x8045);
  link_ok(0x8045, 0x0123);
  static const uint8_t frame[] = {0x23, CMD_DIR_READ, 0x03};
  static const uint8_t want[] = {2, 0x23, 0x01, 0x45, 0x80, 0x45, 0x80, 0x23, 0x01};

  TEST_ASSERT_NULL(route(frame, sizeof frame));

  TEST_ASSERT_EQUAL_UINT32(sizeof want, s_out.len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, s_buf, sizeof want);
  TEST_ASSERT_EQUAL_HEX8(0xAB, s_buf[sizeof want]);
}

void test_commands_list_of_no_link_is_a_zero_count(void) {
  static const uint8_t frame[] = {0x23, CMD_DIR_READ, 0x03};
  s_out.cap = 1;

  TEST_ASSERT_NULL(route(frame, sizeof frame));

  TEST_ASSERT_EQUAL_UINT32(1, s_out.len);
  TEST_ASSERT_EQUAL_HEX8(0, s_buf[0]);
}

void test_commands_list_fits_exactly_the_room_of_its_links(void) {
  reg(0);
  reg(1);
  reg(2);
  link_ok(pid(0), pid(1));
  link_ok(pid(0), pid(2));
  static const uint8_t frame[] = {0x23, CMD_DIR_READ, 0x03};
  s_out.cap = 1 + 2 * sizeof(data_matrix_link_t);

  TEST_ASSERT_NULL(route(frame, sizeof frame));

  TEST_ASSERT_EQUAL_UINT32(9, s_out.len);
  TEST_ASSERT_EQUAL_HEX8(2, s_buf[0]);
  TEST_ASSERT_EQUAL_HEX8(0xAB, s_buf[9]);
}

void test_commands_list_with_room_for_less_than_its_links_is_out_full_with_the_need(void) {
  reg(0);
  reg(1);
  reg(2);
  link_ok(pid(0), pid(1));
  link_ok(pid(0), pid(2));
  static const uint8_t frame[] = {0x23, CMD_DIR_READ, 0x03};
  s_out.cap = 2 * sizeof(data_matrix_link_t); /* one byte short */

  err_h e = route(frame, sizeof frame);

  err_h full = err_cause(err_cause(e));
  TEST_ASSERT_EQUAL_HEX32(ERR_CMD_OUT_FULL, err_tag(full));
  TEST_ASSERT_EQUAL_UINT16(9, ERR_DATA(full, ERR_CMD_OUT_FULL)->need);
  TEST_ASSERT_EQUAL_UINT16(8, ERR_DATA(full, ERR_CMD_OUT_FULL)->cap);
  assert_op_error(ERR_CMD_OUT_FULL, e);
  TEST_ASSERT_EQUAL_HEX8(0xAB, s_buf[0]); /* no count */
  TEST_ASSERT_EQUAL_HEX8(0xAB, s_buf[5]); /* no link past the room */
  TEST_ASSERT_EQUAL_UINT32(0, s_out.len);
}

void test_commands_list_with_no_room_at_all_is_out_full_of_one(void) {
  static const uint8_t frame[] = {0x23, CMD_DIR_READ, 0x03};
  s_out.cap = 0;

  err_h e = route(frame, sizeof frame);

  err_h full = err_cause(err_cause(e));
  TEST_ASSERT_EQUAL_HEX32(ERR_CMD_OUT_FULL, err_tag(full));
  TEST_ASSERT_EQUAL_UINT16(1, ERR_DATA(full, ERR_CMD_OUT_FULL)->need);
  TEST_ASSERT_EQUAL_UINT16(0, ERR_DATA(full, ERR_CMD_OUT_FULL)->cap);
  assert_op_error(ERR_CMD_OUT_FULL, e);
  TEST_ASSERT_EQUAL_HEX8(0xAB, s_buf[0]);
}

void test_commands_sides_are_write_for_connect_and_disconnect_and_read_for_list(void) {
  static const uint8_t read_connect[] = {0x23, CMD_DIR_READ, 0x01};
  static const uint8_t read_disconnect[] = {0x23, CMD_DIR_READ, 0x02};
  static const uint8_t write_list[] = {0x23, CMD_DIR_WRITE, 0x03, 0, 0, 0, 0};

  assert_op_error(ERR_CMD_DIRECTION, route(read_connect, sizeof read_connect));
  assert_op_error(ERR_CMD_DIRECTION, route(read_disconnect, sizeof read_disconnect));
  assert_op_error(ERR_CMD_DIRECTION, route(write_list, sizeof write_list));
}
