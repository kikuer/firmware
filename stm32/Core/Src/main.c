#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "freertos_app.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "board_reliability.h"

static void system_clock_config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clocks = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    /* Match the reference project: internal HSI, 16 MHz, PLL disabled. */
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_NONE;
    configASSERT(HAL_RCC_OscConfig(&osc) == HAL_OK);
    clocks.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                       RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clocks.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clocks.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clocks.APB1CLKDivider = RCC_HCLK_DIV1;
    clocks.APB2CLKDivider = RCC_HCLK_DIV1;
    configASSERT(HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_0) == HAL_OK);
}

int main(void)
{
    configASSERT(HAL_Init() == HAL_OK);
    /* HAL_Init ignores the status returned by HAL_InitTick. */
    configASSERT(HAL_InitTick(TICK_INT_PRIORITY) == HAL_OK);
    system_clock_config();
    configASSERT(HAL_InitTick(TICK_INT_PRIORITY) == HAL_OK);
    led_init();
    led0_pwm_enable(75U);
    beep_init();
    key_init();
    board_reliability_init();
    freertos_app_start();
    for (;;) { }
}
