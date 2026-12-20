#include "stm32f4xx_hal.h"
#include "lcd.h"

volatile uint32_t lcd_test_status, lcd_test_heartbeat;
volatile uint16_t lcd_test_id, lcd_test_width, lcd_test_height;

int main(void)
{
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK) {
        lcd_test_status = 1U;
        for (;;) { }
    }
    if (!LCD_Init()) {
        lcd_test_id = lcddev.id;
        lcd_test_status = 2U; /* Unknown controller; inspect lcd_id_d3 / lcd_id_04. */
        for (;;) { HAL_Delay(500U); ++lcd_test_heartbeat; }
    }
    lcd_test_id = lcddev.id; lcd_test_width = lcddev.width; lcd_test_height = lcddev.height;
    LCD_DemoScreen();
    lcd_test_status = 0U;
    for (;;) {
        LCD_FillRect(16U, 166U, 240U, 28U, LCD_BLACK);
        LCD_ShowString(16U, 170U, "SECONDS:", LCD_WHITE, LCD_BLACK, 2U);
        LCD_ShowUInt(125U, 170U, HAL_GetTick() / 1000U, LCD_GREEN, LCD_BLACK, 2U);
        ++lcd_test_heartbeat;
        HAL_Delay(1000U);
    }
}
