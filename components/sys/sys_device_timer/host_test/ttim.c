/**
 * @file ttim.c
 * @brief ttim, the suite's driver with a timer (timtest.h): create() adds a resource of its own first, then the timer,
 *        so the release of its own resource (LIFO: after the timer's) sees whether the timer was stopped.
 */
#include "timtest.h"

SYS_DEVICE_TYPE_DECLARE(TTIM, 0x7F21)
_Static_assert(TTIM_TYPE == TTIM_TYPE_ID, "timtest.h names the type");

ttim_seen_t ttim_seen[SYS_DEVICE_COUNT];

/** @brief The driver's struct. */
typedef struct {
  uint8_t id;
  sys_device_res_t guard;   /**< Released after the timer */
  sys_device_timer_t timer;
} ttim_t;

#define SYS_DEVICE_CTX ttim_t

/** @brief The guard's release: notes whether the timer still runs. */
static err_h guard_release(void* arg) {
  const ttim_t* c = arg;
  ttim_seen[c->id].running_at_release = c->timer.timer.running ? 1 : 0;
  return NULL;
}

OP_DECLARE_WRITE(OWN_TTIM, OP_TICK) {
  ttim_seen_t* s = &ttim_seen[c->id];
  if (s->ticks < sizeof s->at / sizeof s->at[0]) {
    s->at[s->ticks] = (uint32_t)xTaskGetTickCount();
  }
  s->ticks++;
  s->self = sys_device_self();
  s->gen = sys_device_gen(c->id);
  s->task = xTaskGetCurrentTaskHandle();
  if (s->stop_after != 0u && s->ticks >= s->stop_after) {
    sys_device_timer_stop(&c->timer);
  }
  return s->fail ? ERR_NEW(ERR_T_LOW, .a = c->id) : NULL;
}

OP_DECLARE_WRITE(OWN_TTIM, OP_OTHER) {
  ttim_seen[c->id].others++;
  return NULL;
}

OP_DECLARE_WRITE(OWN_TTIM, OP_START) {
  sys_device_timer_start(&c->timer, args->ms);
  return NULL;
}

OP_DECLARE_WRITE(OWN_TTIM, OP_STOP) {
  sys_device_timer_stop(&c->timer);
  return NULL;
}

OP_DECLARE_WRITE(TC, OP_HOLD) {
  vTaskDelay(pdMS_TO_TICKS(args->ms));
  return NULL;
}

static err_h create(uint8_t id, ttim_t* c, const ttim_cfg_t* cfg) {
  c->id = id;
  ERR_TRY(sys_device_res_add(id, &c->guard, guard_release, c));
  ERR_TRY(sys_device_timer_init(id, &c->timer, cfg->op));
  if (cfg->period != 0u) {
    sys_device_timer_start(&c->timer, cfg->period);
  }
  return cfg->fail != 0u ? ERR_NEW(ERR_T_LOW, .a = id) : NULL;
}

static err_h suspend(ttim_t* c) {
  (void)c;
  return NULL;
}

static err_h resume(ttim_t* c) {
  (void)c;
  return NULL;
}

static const sys_device_op_t k_ops[] = {
    OP_ENTRY_W(OWN_TTIM, OP_TICK),  OP_ENTRY_W(OWN_TTIM, OP_OTHER), OP_ENTRY_W(OWN_TTIM, OP_START),
    OP_ENTRY_W(OWN_TTIM, OP_STOP),  OP_ENTRY_W(TC, OP_HOLD),
};

SYS_DEVICE_TYPE_DEFINE(TTIM, ttim_cfg_t, create, suspend, resume, k_ops)
