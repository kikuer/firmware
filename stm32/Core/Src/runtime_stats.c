#include "stm32f4xx_hal.h"
void industrial_runtime_configure(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0u) {
        DWT->CYCCNT = 0u;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
}
uint32_t industrial_runtime_counter(void) { return DWT->CYCCNT; }
