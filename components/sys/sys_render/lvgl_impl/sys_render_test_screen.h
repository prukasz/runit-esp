/**
 * @file sys_render_test_screen.h
 * @brief Diagnostic LVGL test screen for sys_render (separate from core LVGL driver glue).
 */
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Draws the built-in diagnostic screen (RGB swatches, border, animated bar & counter). */
void sys_render_lvgl_draw_test_screen(void);

/**
 * @brief Clears the references to the test screen's objects and, with `delete_timer`, deletes its timer.
 * Safe when no test screen is active.
 * @param[in] delete_timer true to delete the timer as well
 */
void sys_render_lvgl_clear_test_screen(bool delete_timer);

#ifdef __cplusplus
}
#endif
