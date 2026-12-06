#include "common.h"

volatile uint32_t timer_test_interrupts;

void TIM3_IRQHandler(void)
{
    if (TIM3->SR & TIM_SR_UIF) {
        TIM3->SR = (uint16_t)~TIM_SR_UIF;
        ++timer_test_interrupts;
    }
}

int main(void)
{
    test_platform_init();
    __HAL_RCC_TIM3_CLK_ENABLE();
    TIM3->PSC = 15999U; TIM3->ARR = 99U; /* 16 MHz / 16000 / 100 = 10 Hz */
    TIM3->EGR = TIM_EGR_UG; TIM3->SR = 0U; TIM3->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM3_IRQn, 6, 0); HAL_NVIC_EnableIRQ(TIM3_IRQn);
    TIM3->CR1 = TIM_CR1_CEN;
    for (;;) { __WFI(); }
}
