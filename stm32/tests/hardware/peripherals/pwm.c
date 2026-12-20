#include "common.h"

volatile uint32_t pwm_test_percent, pwm_test_updates_observed;

int main(void)
{
    GPIO_InitTypeDef gpio = {0};
    int direction = 1;
    test_platform_init();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_TIM14_CLK_ENABLE();
    /* PF9 is the active-low red LED, shared with main firmware. */
    gpio.Pin = GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF9_TIM14;
    HAL_GPIO_Init(GPIOF, &gpio);
    TIM14->PSC = 15;
    TIM14->ARR = 999;
    TIM14->CCR1 = 1000;
    TIM14->CCMR1 = TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1PE;
    TIM14->CCER = TIM_CCER_CC1E;
    TIM14->CR1 = TIM_CR1_ARPE;
    TIM14->EGR = TIM_EGR_UG;
    TIM14->SR = 0;
    TIM14->CR1 |= TIM_CR1_CEN;
    for (;;)
    {
        if (TIM14->SR & TIM_SR_UIF)
        {
            TIM14->SR = (uint16_t)~TIM_SR_UIF;
            ++pwm_test_updates_observed;
        }
        pwm_test_percent = (uint32_t)((int)pwm_test_percent + direction);
        if (pwm_test_percent >= 100U || pwm_test_percent == 0U)
            direction = -direction;
        TIM14->CCR1 = 1000U - pwm_test_percent * 10U;
        HAL_Delay(20);
    }
}
