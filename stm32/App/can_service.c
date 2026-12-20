#include "can_service.h"
#include "stm32f4xx_hal.h"
#include <string.h>
#include "industrial_service.h"
#include "freertos_app.h"
#include "board_diagnostics.h"
#include "telemetry_schedule.h"
#ifdef BOOTLOADER_APP
#include "../Bootloader/update_core.h"
#endif

volatile uint32_t can_service_ready;
volatile uint32_t can_service_init_stage;
volatile uint32_t can_service_telemetry_queued;
volatile uint32_t can_service_query_received;
volatile uint32_t can_service_reply_queued;
volatile uint32_t can_service_tx_rejected;
volatile uint32_t can_service_rx_errors;
volatile uint32_t can_service_hal_error;
volatile uint32_t can_service_esr;
volatile uint32_t can_service_init_retries;
volatile uint32_t can_service_bus_off;
volatile uint32_t can_service_bus_off_count;
volatile uint32_t can_service_bus_recovered_count;
volatile uint32_t can_service_tx_expired;
static CAN_HandleTypeDef can1;
static telemetry_schedule_t telemetry;
static uint32_t last_humidity;
static uint32_t last_health;
static uint32_t last_resources;
static uint32_t last_sensor_diag;
static uint32_t last_can_diag;
static uint32_t tx_started[3];
static uint8_t tx_tracked;
static uint8_t industrial_initialized;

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
    for (unsigned i = 0; i < 3U; ++i) {
        if (mailbox == (1U << i)) { tx_started[i] = HAL_GetTick(); tx_tracked |= (uint8_t)(1U << i); break; }
    }
    return 1;
}

static void expire_old_transmissions(uint32_t now)
{
    for (unsigned i = 0; i < 3U; ++i) {
        uint32_t mailbox = 1U << i;
        if (!(tx_tracked & mailbox)) continue;
        if (!HAL_CAN_IsTxMessagePending(&can1, mailbox)) tx_tracked &= (uint8_t)~mailbox;
        else if (can_transmission_expired(now, tx_started[i])) {
            if (HAL_CAN_AbortTxRequest(&can1, mailbox) == HAL_OK) ++can_service_tx_expired;
            tx_tracked &= (uint8_t)~mailbox;
        }
    }
}

#ifdef BOOTLOADER_APP
/* The bootloader validates the latest committed image before jumping here. */
static int running_image(uint8_t response[8])
{
    uint32_t state = UPDATE_ERASED, size = 0, crc = 0;
    for (uint32_t address = UPDATE_META_BASE; address <= UPDATE_META_BASE + UPDATE_META_SIZE - sizeof(update_record_t); address += sizeof(update_record_t)) {
        const volatile uint32_t *record = (const volatile uint32_t *)address;
        uint32_t candidate = record[2];
        if (candidate == UPDATE_ERASED) continue;
        if (candidate != UPDATE_PENDING && candidate != UPDATE_INSTALLED) return 0;
        size = record[0]; crc = record[1]; state = candidate;
    }
    if (state != UPDATE_INSTALLED || size < 8U || size > UPDATE_SLOT_SIZE) return 0;
    for (unsigned i = 0; i < 4U; ++i) { response[i] = (uint8_t)(crc >> (8U * i)); response[i + 4U] = (uint8_t)(size >> (8U * i)); }
    return 1;
}
#endif

int can_service_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    CAN_FilterTypeDef filter = {0};
    if (!industrial_initialized) { industrial_init(HAL_GetTick()); industrial_initialized = 1U; }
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
    /* CAN1 is owned solely by this task; reset after a failed initialization. */
    __HAL_RCC_CAN1_FORCE_RESET();
    __HAL_RCC_CAN1_RELEASE_RESET();
    can1 = (CAN_HandleTypeDef){0};
    can1.Instance = CAN1;
    can1.Init.Prescaler = 2U;
    can1.Init.Mode = CAN_MODE_NORMAL;
    can1.Init.SyncJumpWidth = CAN_SJW_1TQ;
    can1.Init.TimeSeg1 = CAN_BS1_13TQ;
    can1.Init.TimeSeg2 = CAN_BS2_2TQ;
    /* Arbitration loss should retry; old pending frames are bounded below. */
    can1.Init.AutoRetransmission = ENABLE;
    can1.Init.AutoBusOff = ENABLE;
    can_service_init_stage = 1U;
    if (HAL_CAN_Init(&can1) != HAL_OK) goto failure;
    filter.FilterBank = 0U;
    /* Accept only application requests; unrelated traffic must not overflow FIFO0. */
    filter.FilterMode = CAN_FILTERMODE_IDLIST;
    filter.FilterScale = CAN_FILTERSCALE_16BIT;
    filter.FilterIdHigh = 0x7e1u << 5;
    filter.FilterIdLow = 0x7e3u << 5;
    filter.FilterMaskIdHigh = 0x110u << 5;
    filter.FilterMaskIdLow = 0x111u << 5;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    filter.FilterActivation = ENABLE;
    filter.SlaveStartFilterBank = 14U;
    can_service_init_stage = 2U;
    if (HAL_CAN_ConfigFilter(&can1, &filter) != HAL_OK) goto failure;
#ifdef BOOTLOADER_APP
    filter.FilterBank = 1U;
    filter.FilterIdHigh = 0x113u << 5;
    filter.FilterIdLow = 0x113u << 5;
    filter.FilterMaskIdHigh = 0x113u << 5;
    filter.FilterMaskIdLow = 0x113u << 5;
    if (HAL_CAN_ConfigFilter(&can1, &filter) != HAL_OK) goto failure;
#endif
    can_service_init_stage = 3U;
    if (HAL_CAN_Start(&can1) != HAL_OK) goto failure;
    telemetry_schedule_init(&telemetry, HAL_GetTick());
    /* Stagger periodic frames to avoid exhausting the three CAN mailboxes. */
    last_humidity = HAL_GetTick() - 1500U;
    last_health = HAL_GetTick() - 800U;
    last_resources = HAL_GetTick() - 400U;
    last_sensor_diag = HAL_GetTick() - 700U;
    last_can_diag = HAL_GetTick() - 200U;
    tx_tracked = 0U;
    can_service_init_stage = 0U;
    can_service_ready = 1U;
    return 1;
failure:
    ++can_service_init_retries;
    can_service_hal_error = HAL_CAN_GetError(&can1);
    can_service_esr = CAN1->ESR;
    return 0;
}

void can_service_poll(uint16_t adc_raw, uint32_t adc_valid, uint16_t temperature,
                      uint16_t humidity, uint32_t dht_valid)
{
    CAN_RxHeaderTypeDef header;
    uint8_t data[8];
    const uint32_t bus_off = (CAN1->ESR & CAN_ESR_BOFF) != 0U;
    if (bus_off && !can_service_bus_off)
    {
        ++can_service_bus_off_count;
        /* Old telemetry and replies should not be transmitted after recovery. */
        (void)HAL_CAN_AbortTxRequest(&can1, CAN_TX_MAILBOX0 | CAN_TX_MAILBOX1 | CAN_TX_MAILBOX2);
        tx_tracked = 0U;
    }
    else if (!bus_off && can_service_bus_off)
    {
        ++can_service_bus_recovered_count;
    }
    can_service_bus_off = bus_off;
    can_service_esr = CAN1->ESR;
    /* Keep local alarms current even while the controller cannot transmit. */
    industrial_update(HAL_GetTick(), dht_valid != 0U, temperature, freertos_monitor_fault_mask != 0U);
    if (bus_off) return;
    expire_old_transmissions(HAL_GetTick());
    /* Bound work per cycle so a busy bus cannot starve the other tasks. */
    // 限制每轮最多处理 3 帧。
    // 这是一个很重要的实时系统设计思想：
    // 限制单次任务执行时间，避免一个任务长期占用 CPU。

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
            // 把刚才收到的数据原样发送回去，ID 改为 0x7E2。
            if (queue_frame(0x7E2U, data)) ++can_service_reply_queued;
        }
        else if (header.IDE == CAN_ID_STD && header.RTR == CAN_RTR_DATA &&
                 header.StdId == 0x110U && header.DLC == 8U && memcmp(data, "RKH1", 4U) == 0)
        {
            industrial_heartbeat(HAL_GetTick());
        }
        else if (header.IDE == CAN_ID_STD && header.RTR == CAN_RTR_DATA && header.StdId == 0x111U &&
                 header.DLC == 8U && data[0] == 1U && memcmp(data + 4, "CFG1", 4U) == 0)
        {
            uint8_t result = industrial_set_parameters((uint16_t)(data[1] | ((uint16_t)data[2] << 8)), data[3]);
            uint8_t reply[8] = {1U, result, (uint8_t)industrial_temperature_limit,
                                (uint8_t)(industrial_temperature_limit >> 8), (uint8_t)industrial_timeout_seconds,
                                0U, 0U, 0U};
            (void)queue_frame(0x112U, reply);
        }
#ifdef BOOTLOADER_APP
        else if (header.IDE == CAN_ID_STD && header.RTR == CAN_RTR_DATA &&
                 header.StdId == 0x113U && header.DLC == 8U && memcmp(data, "IMGSTAT1", 8U) == 0)
        {
            uint8_t response[8];
            if (running_image(response)) (void)queue_frame(0x114U, response);
        }
        else if (header.IDE == CAN_ID_STD && header.RTR == CAN_RTR_DATA &&
                 header.StdId == 0x7E3U && header.DLC == 8U && memcmp(data, "BOOTUPD1", 8U) == 0)
        {
            /* Lab-only upgrade entry: the CAN bus is assumed trusted. */
            NVIC_SystemReset();
        }
#endif
    }
    if ((uint32_t)(HAL_GetTick() - last_health) >= 1000U)
    {
        uint8_t status[8] = {1U, (uint8_t)industrial_fault_mask, (uint8_t)(industrial_fault_mask >> 8),
                             (uint8_t)industrial_temperature_limit, (uint8_t)(industrial_temperature_limit >> 8),
                             (uint8_t)industrial_timeout_seconds, 0U, 0U};
        if (queue_frame(0x103U, status)) last_health = HAL_GetTick();
    }
    if ((uint32_t)(HAL_GetTick() - last_resources) >= 1000U)
    {
        uint8_t resources[8] = {1U, (uint8_t)board_cpu_busy_permille, (uint8_t)(board_cpu_busy_permille >> 8),
                                (uint8_t)board_stack_min_words, (uint8_t)(board_stack_min_words >> 8),
                                (uint8_t)board_task_count, (uint8_t)can_service_tx_rejected, (uint8_t)(can_service_tx_rejected >> 8)};
        if (queue_frame(0x104U, resources)) last_resources = HAL_GetTick();
    }
    if ((uint32_t)(HAL_GetTick() - last_sensor_diag) >= 1000U)
    {
        uint32_t no_response = freertos_dht_reason_counts[DHT11_NO_RESPONSE];
        uint32_t timing = freertos_dht_reason_counts[DHT11_TIMING_ERROR];
        uint32_t checksum = freertos_dht_reason_counts[DHT11_CHECKSUM_ERROR];
        uint8_t diagnostics[8] = {1U, (uint8_t)freertos_dht_status, (uint8_t)no_response, (uint8_t)(no_response >> 8),
                                  (uint8_t)timing, (uint8_t)(timing >> 8), (uint8_t)checksum, (uint8_t)(checksum >> 8)};
        if (queue_frame(0x105U, diagnostics)) last_sensor_diag = HAL_GetTick();
    }
    if ((uint32_t)(HAL_GetTick() - last_can_diag) >= 1000U)
    {
        uint8_t diagnostics[8] = {1U, (uint8_t)can_service_tx_expired, (uint8_t)(can_service_tx_expired >> 8),
                                  (uint8_t)can_service_rx_errors, (uint8_t)(can_service_rx_errors >> 8),
                                  (uint8_t)can_service_bus_off_count, (uint8_t)(can_service_bus_off_count >> 8),
                                  (uint8_t)can_service_bus_off};
        if (queue_frame(0x106U, diagnostics)) last_can_diag = HAL_GetTick();
    }
    if (telemetry_schedule_due(&telemetry, HAL_GetTick()))
    {
        const uint16_t adc = adc_valid ? adc_raw : 0xFFFFU;
        const uint16_t temp = dht_valid ? temperature : 0x8000U;
        uint8_t payload[8] = {(uint8_t)temp, (uint8_t)(temp >> 8), (uint8_t)adc, (uint8_t)(adc >> 8),
                              0xFFU, 0xFFU, 0xFFU, telemetry.sequence};
        if (queue_frame(0x101U, payload)) {
            telemetry_schedule_sent(&telemetry, HAL_GetTick());
            ++can_service_telemetry_queued;
        }
    }
    if ((uint32_t)(HAL_GetTick() - last_humidity) >= 2000U)
    {
        const uint16_t value = dht_valid ? humidity : 0xFFFFU;
        const uint8_t payload[8] = {(uint8_t)value, (uint8_t)(value >> 8),
                                    0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU};
        if (queue_frame(0x102U, payload)) last_humidity = HAL_GetTick();
    }
    can_service_esr = CAN1->ESR;
}
