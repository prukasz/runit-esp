/**
 * @file host_freertos.h
 * @brief Controls of the host scheduler (src/host_freertos.c): when tasks run and when time passes.
 *
 * Every task has a thread of its own, but only one thread runs at a time and nothing runs by itself: a task runs when
 * the test lets time pass (host_idle, host_ms, host_ticks) or when the test's own code waits for something. Within a
 * pass, tasks run highest priority first. A task runs until it waits for something that is not there; then the next
 * one runs. Time moves only here, one tick at a time, and kernel timers fire as it moves.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/**
 * @brief Lets every task run until none can go on without time passing. Fails the test when they never settle
 *        (tasks that wake each other forever).
 */
void host_idle(void);

/** @brief `ticks` ticks pass, one at a time, with host_idle before the first and after each. */
void host_ticks(uint32_t ticks);

/** @brief `ms` milliseconds pass (rounded up to whole ticks), as host_ticks. */
void host_ms(uint32_t ms);

/** @brief Time jumps `ticks` ahead with no task running meanwhile; timers that come due fire. */
void host_ticks_pass(uint32_t ticks);

/** @brief Gives one task one turn, whatever its priority; one that waits on what is not there gives it back at once. */
void host_task_run(TaskHandle_t task);

/** @brief Whether a task made by the code under test has ended (deleted). */
bool host_task_ended(TaskHandle_t task);

/** @brief Milliseconds since start: the tick count in ms. */
uint64_t host_now_ms(void);

/**
 * @brief Makes the test's code run as an interrupt handler (xPortInIsrContext) until called with false. A wait while
 *        it is set fails the test, as it crashes the board. host_reset clears it.
 */
void host_isr_set(bool in_isr);
