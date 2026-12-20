#include "led.h"
#include "stm32f4xx_hal.h"

static bool pwm_enabled, led0_on;
static uint8_t led0_brightness = 100U;

static void led0_apply_pwm(void)
{
    TIM14->CCR1 = 1000U - (led0_on ? (uint32_t)led0_brightness * 10U : 0U);
}

void led0_set_brightness(uint8_t brightness_percent)
{
    led0_brightness = brightness_percent > 100U ? 100U : brightness_percent;
    if (pwm_enabled) led0_apply_pwm();
}

void led0_pwm_enable(uint8_t brightness_percent)
{
    GPIO_InitTypeDef gpio = {0};
    led0_brightness = brightness_percent > 100U ? 100U : brightness_percent;
    led0_on = false;
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_TIM14_CLK_ENABLE();
    TIM14->CR1 = 0U;
    TIM14->PSC = (HAL_RCC_GetPCLK1Freq() / 1000000U) - 1U;
    TIM14->ARR = 999U;
    TIM14->CCR1 = 1000U;
    TIM14->CCMR1 = TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1PE;
    TIM14->CCER = TIM_CCER_CC1E;
    TIM14->CR1 = TIM_CR1_ARPE;
    TIM14->EGR = TIM_EGR_UG;
    TIM14->CR1 |= TIM_CR1_CEN;
    gpio.Pin = GPIO_PIN_9; gpio.Mode = GPIO_MODE_AF_PP; gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW; gpio.Alternate = GPIO_AF9_TIM14;
    HAL_GPIO_Init(GPIOF, &gpio);
    pwm_enabled = true;
}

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
        if (pwm_enabled) { led0_on = on; led0_apply_pwm(); }
        else HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, level);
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
        if (pwm_enabled) { led0_on = !led0_on; led0_apply_pwm(); }
        else HAL_GPIO_TogglePin(GPIOF, GPIO_PIN_9);
    }
    else if (led == LED_1)
    {
        HAL_GPIO_TogglePin(GPIOF, GPIO_PIN_10);
    }
}
