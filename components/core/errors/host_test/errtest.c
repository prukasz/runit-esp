/**
 * @file errtest.c
 * @brief Registers MODULE_ID_ERRTEST once for every suite that depends on errors, so higher suites can combine
 *        dependencies (such as sys_device and sys_data_provider) without registering the test module twice.
 */
#include "errtest.h"

ERR_MODULE_DEFINE(MODULE_ID_ERRTEST, ERR_ERRTEST_MAP)
