#ifndef INDUSTRIAL_SENSOR_ADC_H
#define INDUSTRIAL_SENSOR_ADC_H

#include <stdint.h>

typedef enum {
    SENSOR_ADC_OK = 0,
    SENSOR_ADC_INIT_ERROR,
    SENSOR_ADC_START_ERROR,
    SENSOR_ADC_TIMEOUT,
    SENSOR_ADC_READ_ERROR,
    SENSOR_ADC_STOP_ERROR,
    SENSOR_ADC_BAD_ARGUMENT
} sensor_adc_status_t;

/* ADC1 channel 5 on PA5; one caller owns this interface. */
sensor_adc_status_t sensor_adc_init(void);
sensor_adc_status_t sensor_adc_read(uint16_t *raw);

#endif
