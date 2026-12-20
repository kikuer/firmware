#include "health_logic.h"

void health_init(health_state_t *s, uint32_t now)
{
    *s = (health_state_t){0};
    s->start_ms = now;
}
void health_heartbeat(health_state_t *s, uint32_t now)
{
    s->heartbeat_seen = 1;
    s->last_heartbeat_ms = now;
}
uint32_t health_update(health_state_t *s, uint32_t now, uint32_t timeout,
                       int valid, uint32_t temperature, uint32_t limit, int task_fault)
{
    uint32_t flags = 0;
    uint32_t reference = s->heartbeat_seen ? s->last_heartbeat_ms : s->start_ms;
    if ((uint32_t)(now - reference) >= timeout) flags |= HEALTH_PEER_TIMEOUT;
    if (valid) {
        s->invalid_active = 0;
        if (temperature >= limit) s->temperature_alarm = 1;
        else if (temperature + 10u <= limit) s->temperature_alarm = 0;
    } else {
        if (!s->invalid_active) { s->invalid_active = 1; s->invalid_since_ms = now; }
        if ((uint32_t)(now - s->invalid_since_ms) >= 7000u) flags |= HEALTH_SENSOR_ERROR;
    }
    if (s->temperature_alarm) flags |= HEALTH_HIGH_TEMPERATURE;
    if (task_fault) flags |= HEALTH_TASK_ERROR;
    return flags;
}
