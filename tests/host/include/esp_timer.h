/**
 * @file esp_timer.h
 * @brief ESP-IDF's `esp_timer.h` on the host (src/host_platform.c).
 *
 * Time is the kernel's tick count (one tick is 1000 / CONFIG_FREERTOS_HZ ms), so it moves only when the test lets it
 * (host_freertos.h). A timer is a kernel software timer: its period is rounded up to whole ticks (at least one), and
 * its callback runs as the tick reaches it.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/** @brief A timer. */
typedef struct esp_timer* esp_timer_handle_t;

/** @brief A timer's callback. */
typedef void (*esp_timer_cb_t)(void* arg);

/** @brief Where a callback runs: on the host, always where the tick moves. */
typedef enum {
  ESP_TIMER_TASK, /**< from the timer task */
  ESP_TIMER_ISR,  /**< from an interrupt */
  ESP_TIMER_MAX,
} esp_timer_dispatch_t;

/** @brief What a timer is made from. */
typedef struct {
  esp_timer_cb_t callback;               /**< called when it fires */
  void* arg;                             /**< given to the callback */
  esp_timer_dispatch_t dispatch_method;  /**< where it runs */
  const char* name;                      /**< for debugging */
  bool skip_unhandled_events;            /**< ignored on the host */
} esp_timer_create_args_t;

/**
 * @brief Makes a timer.
 * @return ESP_OK; ESP_ERR_INVALID_ARG without arguments or a callback; ESP_ERR_NO_MEM.
 */
esp_err_t esp_timer_create(const esp_timer_create_args_t* create_args, esp_timer_handle_t* out_handle);

/** @brief Fires once after `timeout_us`. @return ESP_OK, or ESP_ERR_INVALID_STATE when it runs already. */
esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout_us);

/** @brief Fires every `period` us. @return ESP_OK, or ESP_ERR_INVALID_STATE when it runs already. */
esp_err_t esp_timer_start_periodic(esp_timer_handle_t timer, uint64_t period);

/** @brief Starts it again with `timeout_us`, keeping its kind. @return ESP_OK, or ESP_ERR_INVALID_STATE when stopped. */
esp_err_t esp_timer_restart(esp_timer_handle_t timer, uint64_t timeout_us);

/** @brief Stops it. @return ESP_OK, or ESP_ERR_INVALID_STATE when it does not run. */
esp_err_t esp_timer_stop(esp_timer_handle_t timer);

/** @brief Deletes a stopped timer. @return ESP_OK, or ESP_ERR_INVALID_STATE while it runs. */
esp_err_t esp_timer_delete(esp_timer_handle_t timer);

/** @brief Whether it runs. */
bool esp_timer_is_active(esp_timer_handle_t timer);

/** @brief Microseconds since start: the tick count in us. */
int64_t esp_timer_get_time(void);
