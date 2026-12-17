/**
 * @file fake_nvs_ram.c
 * @brief The store's implementation in RAM (fake_nvs.h): `nvs_store_impl` for the host.
 */
#include <string.h>

#include "fake_nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_store_iface.h"

#include "host_test.h"

#define NAME_MAX_LEN 15u

typedef struct {
  bool used;
  char partition[NAME_MAX_LEN + 1];
  char name[NAME_MAX_LEN + 1];
} space_t;

typedef struct {
  bool used;
  nvs_store_ns_t ns;
  char key[NAME_MAX_LEN + 1];
  uint32_t len;
  uint8_t data[FAKE_NVS_VALUE_BYTES];
} value_t;

static char s_ready[FAKE_NVS_NAMESPACES][NAME_MAX_LEN + 1];  /* initialised partitions */
static space_t s_spaces[FAKE_NVS_NAMESPACES];                /* handle = index + 1 */
static value_t s_values[FAKE_NVS_VALUES];
static uint32_t s_calls[FAKE_NVS_CALLS];
static int64_t s_fail_at[FAKE_NVS_CALLS];                     /* the call number that fails, -1: none */
static uint32_t s_write_ticks;

void fake_nvs_reset(void) {
  memset(s_ready, 0, sizeof s_ready);
  memset(s_spaces, 0, sizeof s_spaces);
  memset(s_values, 0, sizeof s_values);
  memset(s_calls, 0, sizeof s_calls);
  for (int i = 0; i < FAKE_NVS_CALLS; i++) {
    s_fail_at[i] = -1;
  }
  s_write_ticks = 0;
}

void fake_nvs_fail(fake_nvs_call_e call, uint32_t after) {
  s_fail_at[call] = (int64_t)s_calls[call] + after;
}

uint32_t fake_nvs_calls(fake_nvs_call_e call) {
  return s_calls[call];
}

void fake_nvs_write_ticks(uint32_t ticks) {
  s_write_ticks = ticks;
}

/** @brief Counts a call; true when it is the one that fails. */
static bool fails(fake_nvs_call_e call) {
  const bool fail = (int64_t)s_calls[call] == s_fail_at[call];
  s_calls[call]++;
  if (fail) {
    s_fail_at[call] = -1;
  }
  return fail;
}

static err_h esp(esp_err_t code) {
  return ERR_NEW(ERR_ESP_ERR, .code = code);
}

static bool name_ok(const char* name) {
  return name != NULL && strlen(name) <= NAME_MAX_LEN;
}

static bool ready(const char* partition) {
  for (int i = 0; i < FAKE_NVS_NAMESPACES; i++) {
    if (strcmp(s_ready[i], partition) == 0) {
      return true;
    }
  }
  return false;
}

static value_t* find(nvs_store_ns_t ns, const char* key) {
  for (int i = 0; i < FAKE_NVS_VALUES; i++) {
    if (s_values[i].used && s_values[i].ns == ns && strcmp(s_values[i].key, key) == 0) {
      return &s_values[i];
    }
  }
  return NULL;
}

static bool ns_ok(nvs_store_ns_t ns) {
  return ns >= 1 && ns <= FAKE_NVS_NAMESPACES && s_spaces[ns - 1].used;
}

static err_h ram_init(const char* partition) {
  if (fails(FAKE_NVS_INIT)) {
    return esp(ESP_FAIL);
  }
  if (!name_ok(partition)) {
    return esp(ESP_ERR_NVS_KEY_TOO_LONG);
  }
  if (ready(partition)) {
    return NULL;
  }
  for (int i = 0; i < FAKE_NVS_NAMESPACES; i++) {
    if (s_ready[i][0] == '\0') {
      strcpy(s_ready[i], partition);
      return NULL;
    }
  }
  host_fail("fake_nvs: more than %d partitions", FAKE_NVS_NAMESPACES);
}

static err_h ram_open(const char* partition, const char* name, nvs_store_ns_t* ns) {
  if (fails(FAKE_NVS_OPEN)) {
    return esp(ESP_FAIL);
  }
  if (!ready(partition)) {
    return esp(ESP_ERR_NVS_NOT_INITIALIZED);
  }
  if (!name_ok(name)) {
    return esp(ESP_ERR_NVS_KEY_TOO_LONG);
  }
  int free_at = -1;
  for (int i = 0; i < FAKE_NVS_NAMESPACES; i++) {
    if (s_spaces[i].used && strcmp(s_spaces[i].partition, partition) == 0 && strcmp(s_spaces[i].name, name) == 0) {
      *ns = (nvs_store_ns_t)(i + 1);
      return NULL;
    }
    if (!s_spaces[i].used && free_at < 0) {
      free_at = i;
    }
  }
  if (free_at < 0) {
    host_fail("fake_nvs: more than %d namespaces", FAKE_NVS_NAMESPACES);
  }
  s_spaces[free_at].used = true;
  strcpy(s_spaces[free_at].partition, partition);
  strcpy(s_spaces[free_at].name, name);
  *ns = (nvs_store_ns_t)(free_at + 1);
  return NULL;
}

static err_h ram_get(nvs_store_ns_t ns, const char* key, void* buf, uint32_t* len) {
  if (fails(FAKE_NVS_GET)) {
    return esp(ESP_FAIL);
  }
  if (!ns_ok(ns) || len == NULL) {
    host_fail("fake_nvs: get with a namespace not open or no len");
  }
  if (!name_ok(key)) {
    return esp(ESP_ERR_NVS_KEY_TOO_LONG);
  }
  const value_t* v = find(ns, key);
  if (v == NULL) {
    return ERR_NEW(ERR_NVS_NOT_FOUND);
  }
  if (buf != NULL) {
    if (*len < v->len) {
      return esp(ESP_ERR_NVS_INVALID_LENGTH);
    }
    memcpy(buf, v->data, v->len);
  }
  *len = v->len;
  return NULL;
}

static err_h ram_set(nvs_store_ns_t ns, const char* key, const void* data, uint32_t len) {
  if (s_write_ticks > 0) {
    vTaskDelay(s_write_ticks); /* the flash write: another task may run meanwhile */
  }
  if (fails(FAKE_NVS_SET)) {
    return esp(ESP_FAIL);
  }
  if (!ns_ok(ns) || (data == NULL && len > 0)) {
    host_fail("fake_nvs: set with a namespace not open or no data");
  }
  if (!name_ok(key)) {
    return esp(ESP_ERR_NVS_KEY_TOO_LONG);
  }
  if (len > FAKE_NVS_VALUE_BYTES) {
    host_fail("fake_nvs: a value of %lu bytes, more than %d", (unsigned long)len, FAKE_NVS_VALUE_BYTES);
  }
  value_t* v = find(ns, key);
  for (int i = 0; v == NULL && i < FAKE_NVS_VALUES; i++) {
    if (!s_values[i].used) {
      v = &s_values[i];
      *v = (value_t){.used = true, .ns = ns};
      strcpy(v->key, key);
    }
  }
  if (v == NULL) {
    host_fail("fake_nvs: more than %d values", FAKE_NVS_VALUES);
  }
  memcpy(v->data, data, len);
  v->len = len;
  return NULL;
}

static err_h ram_erase(nvs_store_ns_t ns, const char* key) {
  if (fails(FAKE_NVS_ERASE)) {
    return esp(ESP_FAIL);
  }
  if (!ns_ok(ns)) {
    host_fail("fake_nvs: erase with a namespace not open");
  }
  if (key == NULL) {
    for (int i = 0; i < FAKE_NVS_VALUES; i++) {
      if (s_values[i].used && s_values[i].ns == ns) {
        s_values[i].used = false;
      }
    }
    return NULL;
  }
  value_t* v = find(ns, key);
  if (v == NULL) {
    return ERR_NEW(ERR_NVS_NOT_FOUND);
  }
  v->used = false;
  return NULL;
}

static err_h ram_keys(nvs_store_ns_t ns, nvs_store_key_f fn, void* ctx) {
  if (fails(FAKE_NVS_KEYS)) {
    return esp(ESP_FAIL);
  }
  if (!ns_ok(ns)) {
    host_fail("fake_nvs: keys with a namespace not open");
  }
  for (int i = 0; i < FAKE_NVS_VALUES; i++) {
    if (s_values[i].used && s_values[i].ns == ns) {
      fn(s_values[i].key, ctx);
    }
  }
  return NULL;
}

const nvs_store_iface_t nvs_store_impl = {
    .init = ram_init,
    .open = ram_open,
    .get = ram_get,
    .set = ram_set,
    .erase = ram_erase,
    .keys = ram_keys,
};
