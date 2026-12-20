#include "common.h"

volatile uint32_t exti_test_edges, exti_test_presses;
static volatile uint32_t last_edge;

void EXTI0_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_0) != RESET)
    {
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);
        ++exti_test_edges;
        /* Debounce is deliberately deferred to main; ISR never delays. */
        last_edge = HAL_GetTick();
    }
}

int main(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint32_t handled = 0;
    test_platform_init();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_0;
    gpio.Mode = GPIO_MODE_IT_RISING;
    gpio.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_NVIC_SetPriority(EXTI0_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
    for (;;)
    {
        uint32_t observed = exti_test_edges;
        if (observed != handled && (uint32_t)(HAL_GetTick() - last_edge) >= 30U)
        {
            handled = observed;
            if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET)
                ++exti_test_presses;
        }
        HAL_Delay(5);
    }
}
