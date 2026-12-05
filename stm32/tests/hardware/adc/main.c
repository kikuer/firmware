#include "stm32f4xx_hal.h"
#include "sensor_adc.h"

volatile uint32_t adc_test_raw;
volatile uint32_t adc_test_success_count;
volatile uint32_t adc_test_error_count;
volatile sensor_adc_status_t adc_test_status;

int main(void)
{
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK) {
        for (;;) { }
    }
    adc_test_status = sensor_adc_init();
    if (adc_test_status != SENSOR_ADC_OK) {
        ++adc_test_error_count;
        for (;;) { }
    }
    for (;;) {
        uint16_t raw;
        adc_test_status = sensor_adc_read(&raw);
        if (adc_test_status == SENSOR_ADC_OK) {
            adc_test_raw = raw;
            ++adc_test_success_count;
        } else {
            ++adc_test_error_count;
        }
        HAL_Delay(100U);
    }
}
