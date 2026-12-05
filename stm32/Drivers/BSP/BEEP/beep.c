#include "beep.h"
#include "stm32f4xx_hal.h"

void beep_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOF_CLK_ENABLE();
    /* Match the reference project: set PF8 low before enabling output. */
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_8, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_8;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOF, &gpio);
}

void beep_set_level(beep_level_t level)
{
    if (level == BEEP_LEVEL_LOW)
    {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_8, GPIO_PIN_RESET);
    }
    else if (level == BEEP_LEVEL_HIGH)
    {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_8, GPIO_PIN_SET);
    }
}

void beep_on(void)
{
    beep_set_level(BEEP_LEVEL_HIGH);
}

void beep_off(void)
{
    beep_set_level(BEEP_LEVEL_LOW);
}
