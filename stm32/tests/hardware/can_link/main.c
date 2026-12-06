#include "stm32f4xx_hal.h"

/* Temporary bus test: 7E0 heartbeat, 7E1 request, 7E2 echoed response. */
volatile uint32_t can_link_state;
volatile uint32_t can_link_stage;
volatile uint32_t can_link_tx_ok;
volatile uint32_t can_link_tx_failed;
volatile uint32_t can_link_rx_count;
volatile uint32_t can_link_reply_ok;
volatile uint32_t can_link_last_error;
volatile uint32_t can_link_esr;
volatile uint8_t can_link_last_data[8];
static CAN_HandleTypeDef can1;

static void fail(uint32_t stage)
{
    can_link_stage = stage;
    can_link_last_error = HAL_CAN_GetError(&can1);
    can_link_esr = CAN1->ESR;
    can_link_state = 2U;
    for (;;)
    {
    }
}

static int send_frame(uint32_t id, const uint8_t data[8])
{
    CAN_TxHeaderTypeDef tx = {0};
    uint32_t mailbox;
    uint32_t start;
    uint32_t shift;
    uint32_t status;
    tx.StdId = id;
    tx.IDE = CAN_ID_STD;   //Identifier Extension
    tx.RTR = CAN_RTR_DATA; //Remote Transmission Request
    tx.DLC = 8U;
    if (HAL_CAN_AddTxMessage(&can1, &tx, data, &mailbox) != HAL_OK)
    {
        ++can_link_tx_failed;
        can_link_last_error = HAL_CAN_GetError(&can1);
        return 0;
    }
    start = HAL_GetTick();
    while (HAL_CAN_IsTxMessagePending(&can1, mailbox))
    {
        if ((uint32_t)(HAL_GetTick() - start) >= 50U)
        {
            (void)HAL_CAN_AbortTxRequest(&can1, mailbox);
            ++can_link_tx_failed;
            can_link_esr = CAN1->ESR;
            return 0;
        }
    }
    shift = mailbox == CAN_TX_MAILBOX0 ? 0U : mailbox == CAN_TX_MAILBOX1 ? 8U
                                                                         : 16U;
    status = CAN1->TSR; //把当时的发送状态保存下来。

    // RQCP0：bit 0
    // RQCP1：bit 8
    // RQCP2：bit 16

    // CAN_TSR_RQCP0：一个位掩码常量，代表 TSR 寄存器的 RQCP0 位。
    // RQCP0（Request Completed。）：TSR 寄存器中的一个硬件状态标志位。

    CAN1->TSR = CAN_TSR_RQCP0 << shift; //清除刚刚发送完成的那个邮箱的完成标志。Transmit Status Register
    can_link_esr = CAN1->ESR;
    if ((status & (CAN_TSR_TXOK0 << shift)) == 0U)
    {
        ++can_link_tx_failed;
        return 0;
    }
    ++can_link_tx_ok;
    return 1;
}

int main(void)
{
    GPIO_InitTypeDef gpio = {0};
    CAN_FilterTypeDef filter = {0};
    CAN_RxHeaderTypeDef rx;
    uint8_t received[8];
    uint8_t heartbeat[8] = {'S', 'T', 'M', '3', '2', 0, 0, 0};
    uint32_t last_send;
    SystemCoreClockUpdate();
    if (HAL_Init() != HAL_OK || HAL_InitTick(TICK_INT_PRIORITY) != HAL_OK)
        fail(1U);
    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_11;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOA, &gpio);
    gpio.Pin = GPIO_PIN_12;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
    __HAL_RCC_CAN1_CLK_ENABLE();
    can1.Instance = CAN1;
    can1.Init.Prescaler = 2U;
    can1.Init.Mode = CAN_MODE_NORMAL;
    can1.Init.SyncJumpWidth = CAN_SJW_1TQ;
    can1.Init.TimeSeg1 = CAN_BS1_13TQ;
    can1.Init.TimeSeg2 = CAN_BS2_2TQ;
    can1.Init.AutoRetransmission = DISABLE;
    if (HAL_CAN_Init(&can1) != HAL_OK)
        fail(2U);
    filter.FilterBank = 0U; //	使用过滤器组 0
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;  //	双 CAN 过滤器组的分界配置
    if (HAL_CAN_ConfigFilter(&can1, &filter) != HAL_OK)
        fail(3U);
    if (HAL_CAN_Start(&can1) != HAL_OK)
        fail(4U);
    can_link_state = 1U;
    last_send = HAL_GetTick() - 1000U;
    for (;;)
    {
        if (HAL_CAN_GetRxFifoFillLevel(&can1, CAN_RX_FIFO0) > 0U)
        {
            if (HAL_CAN_GetRxMessage(&can1, CAN_RX_FIFO0, &rx, received) != HAL_OK)
                fail(5U);
            if (rx.IDE == CAN_ID_STD && rx.RTR == CAN_RTR_DATA && rx.StdId == 0x7E1U && rx.DLC == 8U)
            {
                ++can_link_rx_count;
                for (unsigned i = 0U; i < 8U; ++i)
                    can_link_last_data[i] = received[i];
                if (send_frame(0x7E2U, received))
                    ++can_link_reply_ok;
            }
        }
        if ((uint32_t)(HAL_GetTick() - last_send) >= 1000U)
        {
            last_send = HAL_GetTick();
            ++heartbeat[7];
            (void)send_frame(0x7E0U, heartbeat);
        }
    }
}
