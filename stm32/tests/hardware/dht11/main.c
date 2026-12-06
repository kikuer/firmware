#include "stm32f4xx_hal.h"
#include "dht11.h"

volatile dht11_status_t dht11_test_status;
volatile uint32_t dht11_test_success_count;
volatile uint32_t dht11_test_error_count;
volatile uint32_t dht11_test_valid;
volatile uint8_t dht11_test_raw[5];
volatile uint8_t dht11_test_humidity_integer, dht11_test_humidity_decimal;
volatile uint8_t dht11_test_temperature_integer, dht11_test_temperature_decimal;

int main(void)
{
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK)
    {
        for (;;)
        {
        }
    }
    dht11_test_status = dht11_init();
    if (dht11_test_status != DHT11_OK)
    {
        ++dht11_test_error_count;
        for (;;)
        {
        }
    }
    HAL_Delay(2000U);
    for (;;)
    {
        uint8_t raw[5];
        unsigned i;
        dht11_start();
        HAL_Delay(20U);
        dht11_test_status = dht11_finish(raw);
        for (i = 0; i < 5U; ++i)
            dht11_test_raw[i] = raw[i];
        if (dht11_test_status == DHT11_OK)
        {
            dht11_test_humidity_integer = raw[0];
            dht11_test_humidity_decimal = raw[1];
            dht11_test_temperature_integer = raw[2];
            dht11_test_temperature_decimal = raw[3];
            dht11_test_valid = 1;
            ++dht11_test_success_count;
        }
        else
        {
            dht11_test_valid = 0;
            ++dht11_test_error_count;
        }
        HAL_Delay(2000U);
    }
}
