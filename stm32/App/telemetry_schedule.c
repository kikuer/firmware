#include "telemetry_schedule.h"
void telemetry_schedule_init(telemetry_schedule_t *s, uint32_t now) { s->last_sent = now - 100u; s->sequence = 0; }
int telemetry_schedule_due(const telemetry_schedule_t *s, uint32_t now) { return (uint32_t)(now - s->last_sent) >= 100u; }
void telemetry_schedule_sent(telemetry_schedule_t *s, uint32_t now) { s->last_sent = now; ++s->sequence; }
int can_transmission_expired(uint32_t now, uint32_t started) { return (uint32_t)(now - started) >= 1000u; }
