#include "stm32f4xx_hal.h"
#include "led.h"

/* 0: starting, 1: running, 2: failed. See README for failure stages. */
volatile uint32_t can_test_state;
volatile uint32_t can_test_failure_stage;
volatile uint32_t can_test_hal_error;
volatile uint32_t can_test_success_count;
volatile uint32_t can_test_last_id;
volatile uint32_t can_test_last_dlc;
volatile uint8_t can_test_last_data[8];

static CAN_HandleTypeDef can1;

static void fail(uint32_t stage)
{
    can_test_hal_error = HAL_CAN_GetError(&can1);
    can_test_failure_stage = stage;
    can_test_state = 2U;
    for (;;)
    {
    }
}

int main(void)
{
    CAN_FilterTypeDef filter = {0};
    CAN_TxHeaderTypeDef tx = {0};
    CAN_RxHeaderTypeDef rx = {0};
    GPIO_InitTypeDef gpio = {0};
    uint8_t data[8];
    uint8_t received[8];
    uint32_t mailbox;

    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK)
        fail(1U);
    led_init();

    /* Provide an idle level during startup; TX is not connected to a pin. */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_11;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOA, &gpio);
    /* Silent internal loopback does not require an external transceiver. */
    __HAL_RCC_CAN1_CLK_ENABLE();
    can1.Instance = CAN1;
    can1.Init.Prescaler = 2U;
    can1.Init.Mode = CAN_MODE_SILENT_LOOPBACK;
    can1.Init.SyncJumpWidth = CAN_SJW_1TQ;
    can1.Init.TimeSeg1 = CAN_BS1_13TQ;
    can1.Init.TimeSeg2 = CAN_BS2_2TQ;
    can1.Init.AutoRetransmission = DISABLE;
    if (HAL_CAN_Init(&can1) != HAL_OK)
        fail(2U);

    filter.FilterBank = 0U;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;  //配置共享过滤器资源的分界
    if (HAL_CAN_ConfigFilter(&can1, &filter) != HAL_OK)
        fail(3U);
    if (HAL_CAN_Start(&can1) != HAL_OK)
        fail(4U);

    tx.StdId = 0x123U;
    tx.IDE = CAN_ID_STD;
    tx.RTR = CAN_RTR_DATA;
    tx.DLC = 8U;
    can_test_state = 1U;
    for (;;)
    {
        for (unsigned i = 0U; i < 8U; ++i)
            data[i] = (uint8_t)(can_test_success_count + i);
        if (HAL_CAN_AddTxMessage(&can1, &tx, data, &mailbox) != HAL_OK)
            fail(5U);
        const uint32_t start = HAL_GetTick();
        while (HAL_CAN_GetRxFifoFillLevel(&can1, CAN_RX_FIFO0) == 0U)
            if ((uint32_t)(HAL_GetTick() - start) >= 100U)
                fail(6U);
        if (HAL_CAN_GetRxMessage(&can1, CAN_RX_FIFO0, &rx, received) != HAL_OK)
            fail(7U);
        can_test_last_id = rx.StdId;
        can_test_last_dlc = rx.DLC;
        for (unsigned i = 0U; i < 8U; ++i)
            can_test_last_data[i] = received[i];
        if (rx.IDE != CAN_ID_STD || rx.RTR != CAN_RTR_DATA ||
            rx.StdId != tx.StdId || rx.DLC != tx.DLC)
            fail(8U);
        for (unsigned i = 0U; i < 8U; ++i)
            if (received[i] != data[i])
                fail(8U);
        ++can_test_success_count;
        led_toggle(LED_0);
        HAL_Delay(1000U);
    }
}
