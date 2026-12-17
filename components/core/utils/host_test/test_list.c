/**
 * @file test_list.c
 * @brief The singly linked list of utils.h (LL_*): append, prepend, delete wherever the node is, and the two walks;
 *        ARRAY_LEN.
 */
#include <stddef.h>

#include "utils.h"

#include "host_test.h"

typedef struct node {
  char name;
  struct node* next;
} node_t;

static node_t a, b, c, d;
static node_t* s_head;

void setUp(void) {
  a = (node_t){.name = 'a', .next = &d}; /* stale `next`: append must clear it */
  b = (node_t){.name = 'b', .next = &d};
  c = (node_t){.name = 'c', .next = &d};
  d = (node_t){.name = 'd', .next = &a};
  s_head = NULL;
}

/** @brief The list as the names of its nodes, walked with LL_FOREACH, at most 8. */
static const char* names(void) {
  static char out[9];
  uint32_t n = 0;
  node_t* el = NULL;
  LL_FOREACH(s_head, el) {
    if (n == 8) {
      break;
    }
    out[n++] = el->name;
  }
  out[n] = '\0';
  return out;
}

void test_list_append_adds_at_the_tail_and_ends_the_list_there(void) {
  LL_APPEND(s_head, &a);
  TEST_ASSERT_EQUAL_STRING("a", names());
  LL_APPEND(s_head, &b);
  LL_APPEND(s_head, &c);

  TEST_ASSERT_EQUAL_STRING("abc", names());
  TEST_ASSERT_NULL(c.next);
}

void test_list_prepend_adds_at_the_head(void) {
  LL_PREPEND(s_head, &a);
  TEST_ASSERT_NULL(a.next);
  LL_PREPEND(s_head, &b);
  LL_PREPEND(s_head, &c);

  TEST_ASSERT_EQUAL_STRING("cba", names());
}

void test_list_delete_unlinks_the_head_a_middle_node_and_the_tail(void) {
  LL_APPEND(s_head, &a);
  LL_APPEND(s_head, &b);
  LL_APPEND(s_head, &c);
  LL_APPEND(s_head, &d);

  LL_DELETE(s_head, &b);
  TEST_ASSERT_EQUAL_STRING("acd", names());
  LL_DELETE(s_head, &a);
  TEST_ASSERT_EQUAL_STRING("cd", names());
  LL_DELETE(s_head, &d);
  TEST_ASSERT_EQUAL_STRING("c", names());
  LL_DELETE(s_head, &c);
  TEST_ASSERT_NULL(s_head);
}

void test_list_delete_of_a_node_not_in_the_list_changes_nothing(void) {
  LL_APPEND(s_head, &a);
  LL_APPEND(s_head, &b);

  LL_DELETE(s_head, &c);

  TEST_ASSERT_EQUAL_STRING("ab", names());
}

void test_list_foreach_of_an_empty_list_runs_no_body(void) {
  node_t* el = &a;
  uint32_t n = 0;

  LL_FOREACH(s_head, el) {
    n++;
  }

  TEST_ASSERT_EQUAL_UINT32(0, n);
  TEST_ASSERT_NULL(el);
}

void test_list_foreach_safe_lets_the_body_delete_the_node_it_is_at(void) {
  LL_APPEND(s_head, &a);
  LL_APPEND(s_head, &b);
  LL_APPEND(s_head, &c);
  LL_APPEND(s_head, &d);
  char seen[5] = {0};
  uint32_t n = 0;
  node_t* el = NULL;
  node_t* tmp = NULL;

  LL_FOREACH_SAFE(s_head, el, tmp) {
    seen[n++] = el->name;
    if (el->name != 'c') {
      LL_DELETE(s_head, el);
      el->next = &a; /* what a freed node may hold: the walk must not follow it */
    }
  }

  TEST_ASSERT_EQUAL_STRING("abcd", seen);
  TEST_ASSERT_EQUAL_STRING("c", names());
}

void test_list_foreach_safe_of_an_empty_list_runs_no_body(void) {
  node_t* el = &a;
  node_t* tmp = &b;
  uint32_t n = 0;

  LL_FOREACH_SAFE(s_head, el, tmp) {
    n++;
  }

  TEST_ASSERT_EQUAL_UINT32(0, n);
}

void test_list_array_len_counts_elements_not_bytes(void) {
  const uint32_t words[7] = {0};
  const node_t nodes[3] = {0};

  TEST_ASSERT_EQUAL_size_t(7, ARRAY_LEN(words));
  TEST_ASSERT_EQUAL_size_t(3, ARRAY_LEN(nodes));
}
