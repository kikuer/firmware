#ifndef INDUSTRIAL_CAN_SERVICE_H
#define INDUSTRIAL_CAN_SERVICE_H
#include <stdint.h>

/* The CAN task is the sole owner of this service and of CAN1. */
int can_service_init(void);
void can_service_poll(uint16_t adc_raw, uint32_t adc_valid, uint16_t temperature,
                      uint16_t humidity, uint32_t dht_valid);

extern volatile uint32_t can_service_ready;
extern volatile uint32_t can_service_init_stage;
extern volatile uint32_t can_service_telemetry_queued;
extern volatile uint32_t can_service_query_received;
extern volatile uint32_t can_service_reply_queued;
extern volatile uint32_t can_service_tx_rejected;
extern volatile uint32_t can_service_rx_errors;
extern volatile uint32_t can_service_hal_error;
extern volatile uint32_t can_service_esr;
extern volatile uint32_t can_service_init_retries;
extern volatile uint32_t can_service_bus_off;
extern volatile uint32_t can_service_bus_off_count;
extern volatile uint32_t can_service_bus_recovered_count;
extern volatile uint32_t can_service_tx_expired;
#endif
