#include "stm32f4xx_hal.h"
#include "beep.h"

int main(void)
{
    /* The startup code uses HSI at 16 MHz, matching the reference project. */
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK)
    {
        for (;;)
        {
        }
    }

    beep_init();
    /* An initial low interval makes the subsequent high pulse identifiable. */
    HAL_Delay(2000U);
    for (;;)
    {
        beep_set_level(BEEP_LEVEL_HIGH);
        HAL_Delay(500U);
        beep_set_level(BEEP_LEVEL_LOW);
        HAL_Delay(1500U);
    }
}
