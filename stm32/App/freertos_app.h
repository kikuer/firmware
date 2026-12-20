#ifndef INDUSTRIAL_FREERTOS_APP_H
#define INDUSTRIAL_FREERTOS_APP_H

#include <stdint.h>
#include "task_monitor.h"
#include "sensor_adc.h"
#include "dht11.h"

/* Call once after clock and LED initialization; does not return. */
void freertos_app_start(void);

/* Debugger-visible counters and current fault mask; see task_monitor.h. */
extern volatile uint32_t freertos_led0_count;
extern volatile uint32_t freertos_led1_count;
extern volatile uint32_t freertos_monitor_count;
extern volatile uint32_t freertos_monitor_fault_mask;
extern volatile uint32_t freertos_key_stable_mask;
extern volatile uint32_t freertos_key_last_event;
extern volatile uint32_t freertos_key_event_count;
extern volatile uint32_t freertos_key_press_count[4];
extern volatile uint32_t freertos_adc_raw;
extern volatile uint32_t freertos_adc_valid;
extern volatile uint32_t freertos_adc_success_count;
extern volatile uint32_t freertos_adc_error_count;
extern volatile sensor_adc_status_t freertos_adc_status;
extern volatile dht11_status_t freertos_dht_status;
extern volatile uint32_t freertos_dht_valid, freertos_dht_success_count, freertos_dht_error_count;
extern volatile uint32_t freertos_dht_temperature_tenths, freertos_dht_humidity_tenths;
extern volatile uint32_t freertos_dht_reason_counts[6];
extern volatile uint32_t freertos_can_count;
extern const char * volatile freertos_failure_file;
extern volatile int freertos_failure_line;
extern const char * volatile freertos_failed_task;

#endif
