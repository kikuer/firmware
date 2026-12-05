#include "can_service.h"
#include "stm32f4xx_hal.h"

volatile uint32_t can_service_ready;
volatile uint32_t can_service_init_stage;
volatile uint32_t can_service_telemetry_queued;
volatile uint32_t can_service_query_received;
volatile uint32_t can_service_reply_queued;
volatile uint32_t can_service_tx_rejected;
volatile uint32_t can_service_rx_errors;
volatile uint32_t can_service_hal_error;
volatile uint32_t can_service_esr;
static CAN_HandleTypeDef can1;
static uint32_t last_telemetry;
static uint8_t sequence;

static int queue_frame(uint32_t id, const uint8_t data[8])
{
    CAN_TxHeaderTypeDef header = {0};
    uint32_t mailbox;
    header.StdId = id;
    header.IDE = CAN_ID_STD;
    header.RTR = CAN_RTR_DATA;
    header.DLC = 8U;
    if (HAL_CAN_AddTxMessage(&can1, &header, data, &mailbox) != HAL_OK)
    {
        ++can_service_tx_rejected;
        can_service_hal_error = HAL_CAN_GetError(&can1);
        return 0;
    }
    return 1;
}

int can_service_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    CAN_FilterTypeDef filter = {0};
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
    can_service_init_stage = 1U;
    if (HAL_CAN_Init(&can1) != HAL_OK) goto failure;
    filter.FilterBank = 0U;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;
    can_service_init_stage = 2U;
    if (HAL_CAN_ConfigFilter(&can1, &filter) != HAL_OK) goto failure;
    can_service_init_stage = 3U;
    if (HAL_CAN_Start(&can1) != HAL_OK) goto failure;
    last_telemetry = HAL_GetTick() - 100U;
    can_service_init_stage = 0U;
    can_service_ready = 1U;
    return 1;
failure:
    can_service_hal_error = HAL_CAN_GetError(&can1);
    can_service_esr = CAN1->ESR;
    return 0;
}

void can_service_poll(uint16_t adc_raw, uint32_t adc_valid)
{
    CAN_RxHeaderTypeDef header;
    uint8_t data[8];
    /* Bound work per cycle so a busy bus cannot starve the other tasks. */
    for (unsigned i = 0; i < 3U && HAL_CAN_GetRxFifoFillLevel(&can1, CAN_RX_FIFO0); ++i)
    {
        if (HAL_CAN_GetRxMessage(&can1, CAN_RX_FIFO0, &header, data) != HAL_OK)
        {
            ++can_service_rx_errors;
            can_service_hal_error = HAL_CAN_GetError(&can1);
            break;
        }
        if (header.IDE == CAN_ID_STD && header.RTR == CAN_RTR_DATA &&
            header.StdId == 0x7E1U && header.DLC == 8U)
        {
            ++can_service_query_received;
            if (queue_frame(0x7E2U, data)) ++can_service_reply_queued;
        }
    }
    if ((uint32_t)(HAL_GetTick() - last_telemetry) >= 100U)
    {
        const uint16_t adc = adc_valid ? adc_raw : 0xFFFFU;
        /* Unimplemented values use explicit invalid sentinels. */
        uint8_t payload[8] = {0x00U, 0x80U, (uint8_t)adc, (uint8_t)(adc >> 8),
                              0xFFU, 0xFFU, 0xFFU, sequence++};
        last_telemetry = HAL_GetTick();
        if (queue_frame(0x101U, payload)) ++can_service_telemetry_queued;
    }
    can_service_esr = CAN1->ESR;
}
