/**
 * @file test_push.c
 * @brief data_matrix_push: the PUSH packet it builds (header, key, head, data), its flags, and when it builds none
 *        (no link, more than a frame).
 */
#include "dmtest.h"

void setUp(void) {
  dm_setup();
}

void tearDown(void) {
  dm_teardown();
}

/** @brief Registers port 0 as a module's stream and links it to probe 1. */
static data_matrix_port_t* stream(uint8_t module) {
  data_matrix_port_t* p = reg_as(0, DATA_MATRIX_PORT(DATA_MATRIX_PORT_MODULE, module));
  reg(1);
  link_ok(p->id, pid(1));
  return p;
}

void test_push_sends_header_head_then_data_nowait_to_every_target(void) {
  static const uint8_t head[] = {0x10, 0x20};
  static const uint8_t data[] = {0x01, 0x02, 0x03};
  static const uint8_t want[] = {0x80, 0x00, 0x24, 0x00, 0x00, 0x10, 0x20, 0x01, 0x02, 0x03};
  data_matrix_port_t* p = stream(0x24);
  reg(2);
  link_ok(p->id, pid(2));

  data_matrix_push(p, 0, head, sizeof head, data, sizeof data);

  for (uint32_t i = 1; i <= 2; i++) {
    TEST_ASSERT_EQUAL_UINT32(1, s_p[i].calls);
    TEST_ASSERT_EQUAL_UINT32(sizeof want, s_p[i].len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(want, s_p[i].data, sizeof want);
    TEST_ASSERT_EQUAL_HEX8(CMD_SEND_NOWAIT, s_p[i].flags);
    TEST_ASSERT_EQUAL_HEX16(0x0024, s_p[i].from);
  }
}

void test_push_urgent_marks_the_header_and_the_flags(void) {
  static const uint8_t want[] = {0x81, 0x00, 0x30, 0x00, 0x00, 0xEE};
  data_matrix_port_t* p = stream(0x30);

  data_matrix_push(p, CMD_SEND_URGENT, NULL, 0, "\xEE", 1);

  TEST_ASSERT_EQUAL_UINT32(sizeof want, s_p[1].len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(want, s_p[1].data, sizeof want);
  TEST_ASSERT_EQUAL_HEX8(CMD_SEND_NOWAIT | CMD_SEND_URGENT, s_p[1].flags);
}

void test_push_key_is_the_low_byte_of_the_ports_name(void) {
  data_matrix_port_t* p = reg_as(0, DATA_MATRIX_PORT(DATA_MATRIX_PORT_SESSION | 0x02, 0x41));
  reg(1);
  link_ok(p->id, pid(1));

  data_matrix_push(p, 0, "h", 1, "", 0);

  TEST_ASSERT_EQUAL_UINT32(CMD_HEAD + 1, s_p[1].len);
  TEST_ASSERT_EQUAL_HEX8(0x41, s_p[1].data[2]);
  TEST_ASSERT_EQUAL_UINT8('h', s_p[1].data[CMD_HEAD]);
}

void test_push_of_a_port_with_no_link_sends_nothing(void) {
  reg_as(0, DATA_MATRIX_PORT(DATA_MATRIX_PORT_MODULE, 0x24));
  reg(1);
  link_ok(pid(1), s_p[0].port.id); /* linked in, not out */

  data_matrix_push(&s_p[0].port, 0, NULL, 0, "x", 1);

  TEST_ASSERT_EQUAL_STRING("", seen());
}

void test_push_of_exactly_a_frame_goes_and_of_one_byte_more_is_dropped(void) {
  static uint8_t data[CMD_FRAME_MAX];
  for (uint32_t i = 0; i < sizeof data; i++) {
    data[i] = (uint8_t)(i * 7u + 3u);
  }
  data_matrix_port_t* p = stream(0x24);
  const uint32_t fits = CMD_FRAME_MAX - CMD_HEAD - 4;

  data_matrix_push(p, 0, data, 4, data + 4, fits);

  TEST_ASSERT_EQUAL_UINT32(1, s_p[1].calls);
  TEST_ASSERT_EQUAL_UINT32(CMD_FRAME_MAX, s_p[1].len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(data, s_p[1].data + CMD_HEAD, CMD_FRAME_MAX - CMD_HEAD);

  data_matrix_push(p, 0, data, 4, data + 4, fits + 1);
  data_matrix_push(p, 0, data, 5, data + 5, fits);

  TEST_ASSERT_EQUAL_UINT32(1, s_p[1].calls);
}
