#ifndef INDUSTRIAL_SERVICE_H
#define INDUSTRIAL_SERVICE_H
#include <stdint.h>
extern volatile uint32_t industrial_fault_mask, industrial_fault_changes;
extern volatile uint32_t industrial_temperature_limit, industrial_timeout_seconds;
extern volatile uint32_t industrial_parameter_saved, industrial_parameter_errors;
extern volatile int32_t industrial_parameter_load_status;
void industrial_init(uint32_t now_ms);
void industrial_heartbeat(uint32_t now_ms);
void industrial_update(uint32_t now_ms, int sensor_valid, uint32_t temperature_tenths, int task_fault);
/* 0 success, 1 invalid input, 2 storage failure. */
uint8_t industrial_set_parameters(uint16_t temperature_tenths, uint16_t timeout_seconds);
#endif
