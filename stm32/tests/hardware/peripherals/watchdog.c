#include "common.h"

volatile uint32_t watchdog_test_reset_observed, watchdog_test_refresh_count, watchdog_test_error;

int main(void)
{
    /* Save the reset cause before clearing the sticky RCC flags. */
    uint32_t was_iwdg = RCC->CSR & RCC_CSR_IWDGRSTF;
    uint32_t start;
    test_platform_init();
    watchdog_test_reset_observed = was_iwdg != 0U;
    RCC->CSR |= RCC_CSR_RMVF;
    __HAL_RCC_LSI_ENABLE();
    start = HAL_GetTick();
    while (!__HAL_RCC_GET_FLAG(RCC_FLAG_LSIRDY)) {
        if ((uint32_t)(HAL_GetTick() - start) >= 100U) { watchdog_test_error = 1; for (;;) { } }
    }
    /* Nominal LSI 32 kHz / 64 gives roughly a 2-second timeout. */
    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 4U;
    IWDG->RLR = 999U;
    start = HAL_GetTick();
    while (IWDG->SR != 0U) {
        if ((uint32_t)(HAL_GetTick() - start) >= 100U) { watchdog_test_error = 2; for (;;) { } }
    }
    IWDG->KR = 0xAAAAU;
    for (;;) {
        IWDG->KR = 0xAAAAU;
        ++watchdog_test_refresh_count;
        HAL_Delay(250U);
        /* On the first boot stop feeding; after watchdog reset keep feeding. */
        if (!watchdog_test_reset_observed && watchdog_test_refresh_count >= 12U) {
            for (;;) { }
        }
    }
}
