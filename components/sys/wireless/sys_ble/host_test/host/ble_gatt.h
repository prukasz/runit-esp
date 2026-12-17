/**
 * @file ble_gatt.h
 * @brief Minimal NimBLE GATT stub header for sys_ble host tests.
 */
#pragma once

#include <stdint.h>

struct ble_gatt_svc_def {
  uint16_t uuid;
};
