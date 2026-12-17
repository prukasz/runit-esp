/**
 * @file fake_app_desc.c
 * @brief The running firmware's description (esp_app_desc.h) on the host: the struct the test writes.
 */
#include "esp_app_desc.h"

esp_app_desc_t fake_app_desc;

const esp_app_desc_t* esp_app_get_description(void) {
  return &fake_app_desc;
}
