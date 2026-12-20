#ifndef INDUSTRIAL_TELEMETRY_SCHEDULE_H
#define INDUSTRIAL_TELEMETRY_SCHEDULE_H
#include <stdint.h>
typedef struct { uint32_t last_sent; uint8_t sequence; } telemetry_schedule_t;
void telemetry_schedule_init(telemetry_schedule_t *schedule, uint32_t now);
int telemetry_schedule_due(const telemetry_schedule_t *schedule, uint32_t now);
/* Call only after the CAN mailbox accepted the frame. */
void telemetry_schedule_sent(telemetry_schedule_t *schedule, uint32_t now);
int can_transmission_expired(uint32_t now, uint32_t started);
#endif
