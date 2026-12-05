#include "led.h"
#include "stm32f4xx_hal.h"

void led_init(void)
{
    // 0. 定义一个 GPIO 初始化配置结构体变量，并将所有成员初始化为 0。
    GPIO_InitTypeDef gpio = {0};

    // 1. 开启 GPIOF 外设时钟
    __HAL_RCC_GPIOF_CLK_ENABLE();

    // 2. 先设置输出高电平，避免初始化瞬间 LED 闪烁
    HAL_GPIO_WritePin(GPIOF,
                      GPIO_PIN_9 | GPIO_PIN_10,
                      GPIO_PIN_SET);

    // 3. 配置 GPIO 参数
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;

    // 4. 应用 GPIO 配置
    HAL_GPIO_Init(GPIOF, &gpio);
}

void led_set(led_id_t led, bool on)
{
    const GPIO_PinState level = on ? GPIO_PIN_RESET : GPIO_PIN_SET;
    if (led == LED_0)
    {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, level);
    }
    else if (led == LED_1)
    {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_10, level);
    }
}

void led_toggle(led_id_t led)
{
    if (led == LED_0)
    {
        HAL_GPIO_TogglePin(GPIOF, GPIO_PIN_9);
    }
    else if (led == LED_1)
    {
        HAL_GPIO_TogglePin(GPIOF, GPIO_PIN_10);
    }
}
