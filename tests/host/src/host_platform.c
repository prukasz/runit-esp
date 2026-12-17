/**
 * @file host_platform.c
 * @brief ESP-IDF's error checks, random numbers, restart, reset reason and esp_timer on the host (esp_err.h,
 *        esp_random.h, esp_system.h, esp_timer.h), with their controls (host_platform.h).
 */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"

#include "host_internal.h"
#include "host_platform.h"
#include "host_test.h"

#define HOST_RANDOM_SEED    0x2545F491u /**< the seed every test starts from */
#define HOST_RANDOM_PUSHED  64          /**< values host_random_push can hold */

/* ---- error codes ------------------------------------------------------------------------------------------------ */

/** @brief A code and its name. */
typedef struct {
  esp_err_t code;    /**< the code */
  const char* name;  /**< its name */
} err_name_t;

#define ERR_NAME(code) {code, #code}

static const err_name_t s_err_names[] = {
    ERR_NAME(ESP_OK),
    ERR_NAME(ESP_FAIL),
    ERR_NAME(ESP_ERR_NO_MEM),
    ERR_NAME(ESP_ERR_INVALID_ARG),
    ERR_NAME(ESP_ERR_INVALID_STATE),
    ERR_NAME(ESP_ERR_INVALID_SIZE),
    ERR_NAME(ESP_ERR_NOT_FOUND),
    ERR_NAME(ESP_ERR_NOT_SUPPORTED),
    ERR_NAME(ESP_ERR_TIMEOUT),
    ERR_NAME(ESP_ERR_INVALID_RESPONSE),
    ERR_NAME(ESP_ERR_INVALID_CRC),
    ERR_NAME(ESP_ERR_INVALID_VERSION),
    ERR_NAME(ESP_ERR_INVALID_MAC),
    ERR_NAME(ESP_ERR_NOT_FINISHED),
    ERR_NAME(ESP_ERR_NOT_ALLOWED),
};

const char* esp_err_to_name(esp_err_t code) {
  for (size_t i = 0; i < sizeof s_err_names / sizeof s_err_names[0]; i++) {
    if (s_err_names[i].code == code) {
      return s_err_names[i].name;
    }
  }
  return "UNKNOWN ERROR";
}

void _esp_error_check_failed(esp_err_t rc, const char* file, int line, const char* function, const char* expression) {
  host_fail("ESP_ERROR_CHECK failed: esp_err_t 0x%x (%s) at %s:%d in %s(): %s", (unsigned)rc, esp_err_to_name(rc),
            file, line, function, expression);
}

void _esp_error_check_failed_without_abort(esp_err_t rc, const char* file, int line, const char* function,
                                           const char* expression) {
  fprintf(stderr, "ESP_ERROR_CHECK_WITHOUT_ABORT failed: esp_err_t 0x%x (%s) at %s:%d in %s(): %s\n", (unsigned)rc,
          esp_err_to_name(rc), file, line, function, expression);
}

/* ---- random numbers --------------------------------------------------------------------------------------------- */

static uint32_t s_random = HOST_RANDOM_SEED;
static uint32_t s_pushed[HOST_RANDOM_PUSHED];
static size_t s_pushed_head;
static size_t s_pushed_count;

void host_random_seed(uint32_t seed) {
  s_random = seed != 0 ? seed : 1u;
}

void host_random_push(uint32_t value) {
  if (s_pushed_count == HOST_RANDOM_PUSHED) {
    host_fail("host_random_push: more than %d values waiting", HOST_RANDOM_PUSHED);
  }
  s_pushed[(s_pushed_head + s_pushed_count) % HOST_RANDOM_PUSHED] = value;
  s_pushed_count++;
}

uint32_t esp_random(void) {
  if (s_pushed_count > 0) {
    const uint32_t value = s_pushed[s_pushed_head];
    s_pushed_head = (s_pushed_head + 1u) % HOST_RANDOM_PUSHED;
    s_pushed_count--;
    return value;
  }
  /* xorshift32 (Marsaglia): never 0 from a seed that is not 0. */
  uint32_t x = s_random;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  s_random = x;
  return x;
}

void esp_fill_random(void* buf, size_t len) {
  uint8_t* out = buf;
  for (size_t at = 0; at < len; at += 4) {
    const uint32_t word = esp_random();
    for (size_t i = 0; i < 4 && at + i < len; i++) {
      out[at + i] = (uint8_t)(word >> (8 * i));
    }
  }
}

/* ---- restart and reset reason ----------------------------------------------------------------------------------- */

static uint32_t s_restarts;
static bool s_restart_expected;
static jmp_buf s_restart_point;
static esp_reset_reason_t s_reset_reason = ESP_RST_POWERON;

uint32_t host_restart_count(void) {
  return s_restarts;
}

void host_reset_reason_set(esp_reset_reason_t reason) {
  s_reset_reason = reason;
}

jmp_buf* host_restart_point(void) {
  return &s_restart_point;
}

void host_restart_expect(bool on) {
  s_restart_expected = on;
}

void esp_restart(void) {
  s_restarts++;
  if (host_in_task()) {
    host_fail("esp_restart() called from a task: call the code that restarts from the test, in HOST_EXPECT_RESTART");
  }
  if (!s_restart_expected) {
    host_fail("esp_restart() called outside HOST_EXPECT_RESTART");
  }
  s_restart_expected = false;
  longjmp(s_restart_point, 1);
}

esp_reset_reason_t esp_reset_reason(void) {
  return s_reset_reason;
}

uint32_t esp_get_free_heap_size(void) {
  return (uint32_t)heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
}

uint32_t esp_get_free_internal_heap_size(void) {
  return (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
}

uint32_t esp_get_minimum_free_heap_size(void) {
  return (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT);
}

/* ---- esp_timer -------------------------------------------------------------------------------------------------- */

/** @brief An esp_timer: a kernel software timer that calls the timer's callback. */
struct esp_timer {
  esp_timer_cb_t callback; /**< called when it fires */
  void* arg;               /**< given to the callback */
  TimerHandle_t timer;     /**< the kernel's timer */
};

/** @brief Microseconds as ticks, rounded up, at least one. */
static TickType_t us_to_ticks(uint64_t us) {
  const uint64_t ticks = (us * configTICK_RATE_HZ + 999999u) / 1000000u;
  return ticks == 0 ? 1 : (ticks > portMAX_DELAY - 1 ? portMAX_DELAY - 1 : (TickType_t)ticks);
}

/** @brief The kernel timer's callback: the esp_timer's. */
static void timer_fired(TimerHandle_t timer) {
  struct esp_timer* t = pvTimerGetTimerID(timer);
  t->callback(t->arg);
}

esp_err_t esp_timer_create(const esp_timer_create_args_t* create_args, esp_timer_handle_t* out_handle) {
  if (create_args == NULL || create_args->callback == NULL || out_handle == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  struct esp_timer* t = heap_caps_calloc(1, sizeof *t, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (t == NULL) {
    return ESP_ERR_NO_MEM;
  }
  t->callback = create_args->callback;
  t->arg = create_args->arg;
  t->timer = xTimerCreate(create_args->name != NULL ? create_args->name : "esp_timer", 1, pdFALSE, t, timer_fired);
  if (t->timer == NULL) {
    heap_caps_free(t);
    return ESP_ERR_NO_MEM;
  }
  *out_handle = t;
  return ESP_OK;
}

/** @brief Starts a stopped timer: once or every `us`. */
static esp_err_t start(esp_timer_handle_t timer, uint64_t us, bool periodic) {
  if (timer == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  if (xTimerIsTimerActive(timer->timer)) {
    return ESP_ERR_INVALID_STATE;
  }
  vTimerSetReloadMode(timer->timer, periodic ? pdTRUE : pdFALSE);
  (void)xTimerChangePeriod(timer->timer, us_to_ticks(us), 0); /* starts it, from now */
  return ESP_OK;
}

esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout_us) {
  return start(timer, timeout_us, false);
}

esp_err_t esp_timer_start_periodic(esp_timer_handle_t timer, uint64_t period) {
  return start(timer, period, true);
}

esp_err_t esp_timer_restart(esp_timer_handle_t timer, uint64_t timeout_us) {
  if (timer == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  if (!xTimerIsTimerActive(timer->timer)) {
    return ESP_ERR_INVALID_STATE;
  }
  (void)xTimerChangePeriod(timer->timer, us_to_ticks(timeout_us), 0);
  return ESP_OK;
}

esp_err_t esp_timer_stop(esp_timer_handle_t timer) {
  if (timer == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  if (!xTimerIsTimerActive(timer->timer)) {
    return ESP_ERR_INVALID_STATE;
  }
  (void)xTimerStop(timer->timer, 0);
  return ESP_OK;
}

esp_err_t esp_timer_delete(esp_timer_handle_t timer) {
  if (timer == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  if (xTimerIsTimerActive(timer->timer)) {
    return ESP_ERR_INVALID_STATE;
  }
  (void)xTimerDelete(timer->timer, 0);
  heap_caps_free(timer);
  return ESP_OK;
}

bool esp_timer_is_active(esp_timer_handle_t timer) {
  return timer != NULL && xTimerIsTimerActive(timer->timer);
}

int64_t esp_timer_get_time(void) {
  return (int64_t)((uint64_t)xTaskGetTickCount() * 1000000u / configTICK_RATE_HZ);
}

/* ---- reset ------------------------------------------------------------------------------------------------------ */

void host_platform_reset(void) {
  s_random = HOST_RANDOM_SEED;
  s_pushed_head = 0;
  s_pushed_count = 0;
  s_restarts = 0;
  s_restart_expected = false;
  s_reset_reason = ESP_RST_POWERON;
}
