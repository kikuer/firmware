#include "stm32f4xx_hal.h"

/* Reserve TIM6 for the HAL time base; FreeRTOS owns SysTick. */
HAL_StatusTypeDef HAL_InitTick(uint32_t priority)
{
    RCC_ClkInitTypeDef clocks;
    uint32_t latency;
    uint32_t timer_clock;
    uint32_t prescaler;
    if (priority >= (1UL << __NVIC_PRIO_BITS) || uwTickFreq != HAL_TICK_FREQ_1KHZ) return HAL_ERROR;
    HAL_RCC_GetClockConfig(&clocks, &latency);
    timer_clock = HAL_RCC_GetPCLK1Freq();
    if (clocks.APB1CLKDivider != RCC_HCLK_DIV1) timer_clock *= 2U;
    if (timer_clock < 1000000U || (timer_clock % 1000000U) != 0U) return HAL_ERROR;
    prescaler = timer_clock / 1000000U - 1U;
    if (prescaler > 0xffffU) return HAL_ERROR;
    __HAL_RCC_TIM6_CLK_ENABLE();
    HAL_NVIC_DisableIRQ(TIM6_DAC_IRQn);
    TIM6->CR1 = 0U;
    TIM6->PSC = prescaler;
    TIM6->ARR = 1000U * (uint32_t)uwTickFreq - 1U;
    TIM6->EGR = TIM_EGR_UG;
    TIM6->SR = 0U;
    TIM6->DIER = TIM_DIER_UIE;
    HAL_NVIC_ClearPendingIRQ(TIM6_DAC_IRQn);
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, priority, 0U);
    uwTickPrio = priority;
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
    TIM6->CR1 = TIM_CR1_CEN;
    return HAL_OK;
}

void TIM6_DAC_IRQHandler(void)
{
    if ((TIM6->SR & TIM_SR_UIF) != 0U) {
        TIM6->SR = (uint32_t)~TIM_SR_UIF;
        HAL_IncTick();
    }
}

void HAL_SuspendTick(void) { TIM6->DIER &= ~TIM_DIER_UIE; }
void HAL_ResumeTick(void)  { TIM6->DIER |= TIM_DIER_UIE; }
