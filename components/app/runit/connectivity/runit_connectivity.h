/**
 * @file runit_connectivity.h
 * @brief The board's data connectivity setup (runit.md "The board's data").
 */

#pragma once

#include "errors.h"

/**
 * @brief The board's data: the board's own providers (the console, the runIT BLE pair, the raw BLE logs and
 * telemetry, and MQTT), the sessions with their sub-ports and links, LOGS and WATCH to the raw outputs, then BLE
 * (the tables of data_matrix_setup.c). After the modules whose ports it links: sys_log_init (the other modules
 * register their ports before app_main).
 * @return NULL on success, or the first setup error.
 */
MUST_USE err_h runit_data_matrix_setup(void);
