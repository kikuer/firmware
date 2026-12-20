#include "board_reliability.h"
#include "stm32f4xx_hal.h"

volatile uint32_t board_timer_ticks, board_key_up_edges;
volatile uint32_t board_watchdog_ready, board_watchdog_feeds, board_watchdog_reset, board_watchdog_error;

void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_UIF) != 0U) {
        TIM3->SR = (uint32_t)~TIM_SR_UIF;
        ++board_timer_ticks;
    }
}

void EXTI0_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_0) != RESET) {
        __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);
        ++board_key_up_edges; /* Raw edges; Key Task keeps its existing debounce. */
    }
}

void board_reliability_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_0; gpio.Mode = GPIO_MODE_IT_RISING; gpio.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_NVIC_SetPriority(EXTI0_IRQn, 6U, 0U);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
    __HAL_RCC_TIM3_CLK_ENABLE();
    TIM3->CR1 = 0U;
    /* Main firmware fixes APB1 to the 16 MHz HSI, with no APB division. */
    TIM3->PSC = 15999U; TIM3->ARR = 99U;
    TIM3->EGR = TIM_EGR_UG; TIM3->SR = 0U; TIM3->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM3_IRQn, 6U, 0U);
    HAL_NVIC_EnableIRQ(TIM3_IRQn);
    TIM3->CR1 = TIM_CR1_CEN;
}

int board_watchdog_start(void)
{
    uint32_t start;
    board_watchdog_reset = (RCC->CSR & RCC_CSR_IWDGRSTF) != 0U;
    RCC->CSR |= RCC_CSR_RMVF;
    __HAL_RCC_LSI_ENABLE();
    start = HAL_GetTick();
    while (!__HAL_RCC_GET_FLAG(RCC_FLAG_LSIRDY)) {
        if ((uint32_t)(HAL_GetTick() - start) >= 100U) { board_watchdog_error = 1U; return 0; }
    }
    /* A debugger halt must not reset the board while inspecting it. */
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP;
    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 4U; IWDG->RLR = 4095U; /* About 8 s at nominal LSI. */
    start = HAL_GetTick();
    while (IWDG->SR != 0U) {
        if ((uint32_t)(HAL_GetTick() - start) >= 100U) { board_watchdog_error = 2U; return 0; }
    }
    IWDG->KR = 0xAAAAU;
    board_watchdog_ready = 1U;
    return 1;
}

void board_watchdog_refresh(void)
{
    if (board_watchdog_ready) {
        IWDG->KR = 0xAAAAU;
        ++board_watchdog_feeds;
    }
}
