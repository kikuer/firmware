#include "common.h"

volatile uint32_t i2c_test_ok, i2c_test_errors, i2c_test_status, i2c_test_hal_error;
volatile uint8_t i2c_test_eeprom_byte;

int main(void)
{
    I2C_HandleTypeDef bus = {0};
    GPIO_InitTypeDef gpio = {0};
    test_platform_init();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio);
    bus.Instance = I2C1;
    bus.Init.ClockSpeed = 100000;
    bus.Init.DutyCycle = I2C_DUTYCYCLE_2;
    bus.Init.OwnAddress1 = 0;
    bus.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    bus.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    bus.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    bus.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&bus) != HAL_OK)
    {
        i2c_test_status = 1;
        for (;;)
        {
        }
    }
    for (;;)
    {
        uint8_t value;
        /* Current-address read: does not program or erase EEPROM contents. */
        HAL_StatusTypeDef status = HAL_I2C_Master_Receive(&bus, 0x50U << 1, &value, 1, 100);
        if (status == HAL_OK)
        {
            i2c_test_eeprom_byte = value;
            i2c_test_status = 0;
            ++i2c_test_ok;
        }
        else
        {
            i2c_test_status = 2;
            i2c_test_hal_error = HAL_I2C_GetError(&bus);
            ++i2c_test_errors;
        }
        HAL_Delay(1000);
    }
}
