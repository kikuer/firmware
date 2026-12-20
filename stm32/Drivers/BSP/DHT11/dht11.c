#include "dht11.h"
#include "stm32f4xx_hal.h"

#define DHT_PIN GPIO_PIN_9

static uint32_t cycles_per_us;

static int wait_level(uint32_t high, uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    while (((GPIOG->IDR & DHT_PIN) != 0U) != (high != 0U))
    {
        if ((uint32_t)(DWT->CYCCNT - start) >= timeout_us * cycles_per_us)
        {
            return 0;
        }
    }
    return 1;
}

dht11_status_t dht11_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint32_t start;

    cycles_per_us = SystemCoreClock / 1000000U;
    if (cycles_per_us == 0U || SystemCoreClock % 1000000U != 0U)
    {
        return DHT11_TIMEBASE_ERROR;
    }
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    /* The scheduler may already use this free-running counter for statistics. */
    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0U) {
        DWT->CYCCNT = 0;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }
    start = DWT->CYCCNT;
    __NOP();
    __NOP();
    __NOP();
    if (DWT->CYCCNT == start)
    {
        return DHT11_TIMEBASE_ERROR;
    }

    __HAL_RCC_GPIOG_CLK_ENABLE();
    GPIOG->BSRR = DHT_PIN; /* Release the open-drain line before enabling it. */
    gpio.Pin = DHT_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOG, &gpio);
    return DHT11_OK;
}

void dht11_start(void)
{
    GPIOG->BSRR = (uint32_t)DHT_PIN << 16U;
}

dht11_status_t dht11_finish(uint8_t raw[5])
{
    dht11_status_t status = DHT11_OK;
    unsigned bit;

    for (bit = 0; bit < 5U; ++bit)
        raw[bit] = 0;
    /* Call from a high-priority task. Interrupts are allowed between bits. */
    GPIOG->BSRR = DHT_PIN;
    if (!wait_level(0, 100U) || !wait_level(1, 120U) || !wait_level(0, 120U))
    {
        status = DHT11_NO_RESPONSE;
        goto done;
    }
    for (bit = 0; bit < 40U; ++bit)
    {
        uint32_t start;
        uint32_t irq_state = __get_PRIMASK();
        /* Protect one pulse at a time. A missing edge is bounded by the
           timeout; pending interrupts run between successive bits. */
        __disable_irq();
        if (!wait_level(1, 100U))
        {
            __set_PRIMASK(irq_state);
            status = DHT11_TIMING_ERROR;
            goto done;
        }
        start = DWT->CYCCNT;
        if (!wait_level(0, 110U))
        {
            __set_PRIMASK(irq_state);
            status = DHT11_TIMING_ERROR;
            goto done;
        }
        raw[bit / 8U] = (uint8_t)((raw[bit / 8U] << 1U) |
                                  ((uint32_t)(DWT->CYCCNT - start) > 50U * cycles_per_us ? 1U : 0U));
        __set_PRIMASK(irq_state);
    }
    if ((uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]) != raw[4])
    {
        status = DHT11_CHECKSUM_ERROR;
    }
done:
    GPIOG->BSRR = DHT_PIN;
    return status;
}
