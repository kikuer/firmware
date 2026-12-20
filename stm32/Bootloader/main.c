#include "stm32f4xx_hal.h"
#include "update_core.h"
#include <string.h>

#define REQUEST_ID 0x7e4u
#define REPLY_ID 0x7e5u
#define CMD_SIZE 1u
#define CMD_BEGIN 2u
#define CMD_DATA 3u
#define CMD_FINISH 4u

static CAN_HandleTypeDef can;
static update_session_t session;
static uint32_t requested_size, last_activity;
static int install_ready;

static void feed(void) { IWDG->KR = 0xaaaau; }
static int flash_read(uint32_t address, void *data, size_t size)
{
    if (address < 0x08000000u || size > 0x100000u || address - 0x08000000u > 0x100000u - size) return 0;
    memcpy(data, (const void *)address, size);
    feed();
    return 1;
}
static int flash_word(uint32_t address, uint32_t word)
{
    HAL_StatusTypeDef status;
    if ((address & 3u) || address < UPDATE_APP_BASE || address >= 0x08100000u) return 0;
    feed();
    if (HAL_FLASH_Unlock() != HAL_OK) return 0;
    status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, word);
    (void)HAL_FLASH_Lock();
    return status == HAL_OK && *(const uint32_t *)address == word;
}
static int erase_sectors(uint32_t first, uint32_t last)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t error;
    if (HAL_FLASH_Unlock() != HAL_OK) return 0;
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3; /* Board supply: 3.3 V. */
    erase.NbSectors = 1u;
    for (erase.Sector = first; erase.Sector <= last; ++erase.Sector) {
        feed();
        if (HAL_FLASHEx_Erase(&erase, &error) != HAL_OK) { (void)HAL_FLASH_Lock(); return 0; }
    }
    (void)HAL_FLASH_Lock();
    return 1;
}
static int erase_stage(void) { return erase_sectors(FLASH_SECTOR_8, FLASH_SECTOR_10); }
static int erase_app(void) { return erase_sectors(FLASH_SECTOR_5, FLASH_SECTOR_7); }

static int can_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    CAN_FilterTypeDef filter = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_11 | GPIO_PIN_12; gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL; gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH; gpio.Alternate = GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOA, &gpio);
    __HAL_RCC_CAN1_CLK_ENABLE();
    can.Instance = CAN1; can.Init.Prescaler = 2u; can.Init.Mode = CAN_MODE_NORMAL;
    can.Init.SyncJumpWidth = CAN_SJW_1TQ; can.Init.TimeSeg1 = CAN_BS1_13TQ;
    can.Init.TimeSeg2 = CAN_BS2_2TQ; can.Init.AutoBusOff = ENABLE;
    if (HAL_CAN_Init(&can) != HAL_OK) return 0;
    filter.FilterBank = 0; filter.FilterMode = CAN_FILTERMODE_IDMASK; filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh = REQUEST_ID << 5; filter.FilterMaskIdHigh = 0x7ffu << 5;
    filter.FilterFIFOAssignment = CAN_FILTER_FIFO0; filter.FilterActivation = ENABLE; filter.SlaveStartFilterBank = 14u;
    return HAL_CAN_ConfigFilter(&can, &filter) == HAL_OK && HAL_CAN_Start(&can) == HAL_OK;
}
static uint32_t get32(const uint8_t *p)
{ return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void reply(uint8_t cmd, int ok, uint32_t offset)
{
    CAN_TxHeaderTypeDef header = {0};
    uint32_t mailbox;
    uint8_t data[8] = {cmd, (uint8_t)(ok ? 0u : 1u), (uint8_t)offset, (uint8_t)(offset >> 8), (uint8_t)(offset >> 16), 0, 0, 0};
    header.StdId = REPLY_ID; header.IDE = CAN_ID_STD; header.RTR = CAN_RTR_DATA; header.DLC = 8;
    if (HAL_CAN_AddTxMessage(&can, &header, data, &mailbox) == HAL_OK) {
        uint32_t start = HAL_GetTick();
        while (HAL_CAN_IsTxMessagePending(&can, mailbox) && (uint32_t)(HAL_GetTick() - start) < 200u) feed();
        if (HAL_CAN_IsTxMessagePending(&can, mailbox)) (void)HAL_CAN_AbortTxRequest(&can, mailbox);
    }
}
static void poll_request(void)
{
    CAN_RxHeaderTypeDef header;
    uint8_t data[8];
    uint32_t offset, word;
    int ok = 0;
    if (!HAL_CAN_GetRxFifoFillLevel(&can, CAN_RX_FIFO0) || HAL_CAN_GetRxMessage(&can, CAN_RX_FIFO0, &header, data) != HAL_OK) return;
    if (header.IDE != CAN_ID_STD || header.RTR != CAN_RTR_DATA || header.StdId != REQUEST_ID || header.DLC != 8u) return;
    last_activity = HAL_GetTick();
    offset = (uint32_t)data[1] | ((uint32_t)data[2] << 8) | ((uint32_t)data[3] << 16);
    if (install_ready && data[0] != CMD_FINISH) { reply(data[0], 0, offset); return; }
    switch (data[0]) {
    case CMD_SIZE:
        requested_size = get32(data + 1);
        ok = requested_size >= 8u && requested_size <= UPDATE_SLOT_SIZE;
        reply(CMD_SIZE, ok, 0); break;
    case CMD_BEGIN:
        word = get32(data + 1);
        if (session.receiving && session.size == requested_size && session.crc == word) ok = 1;
        else ok = update_begin(&session, requested_size, word);
        reply(CMD_BEGIN, ok, 0); break;
    case CMD_DATA:
        ok = update_data(&session, offset, get32(data + 4));
        reply(CMD_DATA, ok, offset); break;
    case CMD_FINISH:
        ok = install_ready || update_finish(&session);
        if (ok) install_ready = 1;
        reply(CMD_FINISH, ok, 0); break;
    default: break;
    }
    /* Erase and CRC may take seconds; don't count that as idle time. */
    last_activity = HAL_GetTick();
}

static void jump_to_app(void)
{
    uint32_t stack = *(const uint32_t *)UPDATE_APP_BASE;
    uint32_t entry = *(const uint32_t *)(UPDATE_APP_BASE + 4u);
    (void)HAL_CAN_Stop(&can);
    __disable_irq();
    SysTick->CTRL = 0; TIM6->CR1 = 0;
    for (unsigned i = 0; i < 8u; ++i) { NVIC->ICER[i] = 0xffffffffu; NVIC->ICPR[i] = 0xffffffffu; }
    SCB->VTOR = UPDATE_APP_BASE;
    __DSB(); __ISB();
    /* No C code or stack accesses after switching MSP. */
    __asm volatile ("msr msp, %0\n cpsie i\n bx %1" :: "r"(stack), "r"(entry) : "memory");
    __builtin_unreachable();
}

int main(void)
{
    int valid;
    (void)HAL_Init();
    session.storage = (update_storage_t){flash_read, flash_word, erase_stage, erase_app};
    valid = update_recover(&session.storage);
    if (!can_init()) { if (valid) jump_to_app(); for (;;) feed(); }
    last_activity = HAL_GetTick();
    for (;;) {
        feed(); poll_request();
        int action = update_idle_action(install_ready, valid, (uint32_t)(HAL_GetTick() - last_activity));
        if (action == UPDATE_RESET) NVIC_SystemReset();
        else if (action == UPDATE_BOOT_APP) jump_to_app();
    }
}
