#include "stm32f4xx_hal.h"
#include "key.h"
#include "led.h"
#include "key_debounce.h"

volatile uint32_t key_test_raw_mask;
volatile uint32_t key_test_stable_mask;
volatile uint32_t key_test_press_count[4];

int main(void)
{
    key_debounce_t debounce;
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK)
    {
        for (;;)
        {
        }
    }
    led_init();
    key_init();
    key_debounce_init(&debounce);

    for (;;)
    {
        key_test_raw_mask = key_read_pressed();
        uint32_t events = key_debounce_update(&debounce, key_test_raw_mask);
        key_test_stable_mask = debounce.stable;
        for (unsigned i = 0; i < 4U; ++i)
        {
            if ((events & (1U << i)) != 0U)
                ++key_test_press_count[i];
        }
        /* A distinct LED pattern for each key; simultaneous keys follow this order. */
        if ((events & KEY_LEFT) != 0U)
        {
            led_set(LED_0, true);
            led_set(LED_1, false);
        }
        if ((events & KEY_DOWN) != 0U)
        {
            led_set(LED_0, true);
            led_set(LED_1, true);
        }
        if ((events & KEY_RIGHT) != 0U)
        {
            led_set(LED_0, false);
            led_set(LED_1, true);
        }
        if ((events & KEY_UP) != 0U)
        {
            led_set(LED_0, false);
            led_set(LED_1, false);
        }
        HAL_Delay(10U);
    }
}
