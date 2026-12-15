/**
 * @file main.c
 * @brief Firmware entry point: starts runIT and leaves the app_main task idle.
 */

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "runit.h"

/** @brief ESP-IDF entry point: starts runIT and parks the main task forever. */
void app_main(void) {
  runit_start();
  while (1) {
    vTaskDelay(portMAX_DELAY);
  }
}
