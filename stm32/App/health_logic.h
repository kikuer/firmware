#ifndef INDUSTRIAL_HEALTH_LOGIC_H
#define INDUSTRIAL_HEALTH_LOGIC_H
#include <stdint.h>

enum { HEALTH_PEER_TIMEOUT = 1u, HEALTH_SENSOR_ERROR = 2u,
       HEALTH_HIGH_TEMPERATURE = 4u, HEALTH_TASK_ERROR = 8u };
typedef struct {
    uint32_t start_ms, last_heartbeat_ms, invalid_since_ms;
    uint8_t heartbeat_seen, invalid_active, temperature_alarm;
} health_state_t;

void health_init(health_state_t *state, uint32_t now_ms);
void health_heartbeat(health_state_t *state, uint32_t now_ms);
uint32_t health_update(health_state_t *state, uint32_t now_ms, uint32_t timeout_ms,
                       int sensor_valid, uint32_t temperature_tenths,
                       uint32_t limit_tenths, int task_fault);
#endif
