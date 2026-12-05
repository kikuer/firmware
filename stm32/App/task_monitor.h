#ifndef INDUSTRIAL_TASK_MONITOR_H
#define INDUSTRIAL_TASK_MONITOR_H

#include <stdint.h>

#define TASK_MONITOR_LED0_TIMEOUT (1UL << 0)
#define TASK_MONITOR_LED1_TIMEOUT (1UL << 1)

typedef struct
{
    uint32_t last_count[2];
    uint32_t last_seen_tick[2];
} task_monitor_t;

void task_monitor_init(task_monitor_t *monitor, uint32_t now);
uint32_t task_monitor_update(task_monitor_t *monitor, uint32_t now,
                             uint32_t led0_count, uint32_t led1_count,
                             uint32_t led0_timeout, uint32_t led1_timeout);
#endif
