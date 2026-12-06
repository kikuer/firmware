#ifndef PERIPHERAL_TEST_COMMON_H
#define PERIPHERAL_TEST_COMMON_H
#include "stm32f4xx_hal.h"

/* All tests use the reset HSI clock (16 MHz) and the project's TIM6 tick. */
static inline void test_platform_init(void)
{
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK)
        for (;;) { }
}
#endif
