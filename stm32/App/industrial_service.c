#include "industrial_service.h"
#include "health_logic.h"
#include "parameter_store.h"
#include "stm32f4xx_hal.h"

volatile uint32_t industrial_fault_mask, industrial_fault_changes;
volatile uint32_t industrial_temperature_limit, industrial_timeout_seconds;
volatile uint32_t industrial_parameter_saved, industrial_parameter_errors;
volatile int32_t industrial_parameter_load_status;
static health_state_t health;
static int has_committed_parameters;

static int read_word(uint32_t address, uint32_t *word)
{
    if (address < PARAMETER_FLASH_BASE || address >= PARAMETER_FLASH_BASE + PARAMETER_FLASH_SIZE || (address & 3u)) return 0;
    *word = *(const uint32_t *)address;
    return 1;
}
static int write_word(uint32_t address, uint32_t word)
{
    HAL_StatusTypeDef status;
    if (address < PARAMETER_FLASH_BASE || address >= PARAMETER_FLASH_BASE + PARAMETER_FLASH_SIZE || (address & 3u)) return 0;
    if (HAL_FLASH_Unlock() != HAL_OK) return 0;
    status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, word);
    (void)HAL_FLASH_Lock();
    return status == HAL_OK && *(const uint32_t *)address == word;
}
static const parameter_storage_t storage = {read_word, write_word};

void industrial_init(uint32_t now)
{
    parameters_t p;
    industrial_parameter_load_status = parameters_load(&storage, &p);
    if (industrial_parameter_load_status < 0) ++industrial_parameter_errors;
    has_committed_parameters = industrial_parameter_load_status > 0;
    industrial_temperature_limit = p.temperature_tenths;
    industrial_timeout_seconds = p.timeout_seconds;
    health_init(&health, now);
}
void industrial_heartbeat(uint32_t now) { health_heartbeat(&health, now); }
void industrial_update(uint32_t now, int valid, uint32_t temperature, int task_fault)
{
    uint32_t mask = health_update(&health, now, industrial_timeout_seconds * 1000u, valid,
                                  temperature, industrial_temperature_limit, task_fault);
    if (mask != industrial_fault_mask) ++industrial_fault_changes;
    industrial_fault_mask = mask;
}
uint8_t industrial_set_parameters(uint16_t temperature, uint16_t timeout)
{
    parameters_t p = {temperature, timeout};
    if (!parameters_valid(p)) return 1;
    if (has_committed_parameters && temperature == industrial_temperature_limit && timeout == industrial_timeout_seconds) return 0;
    if (!parameters_save(&storage, p)) { ++industrial_parameter_errors; return 2; }
    industrial_temperature_limit = temperature;
    industrial_timeout_seconds = timeout;
    has_committed_parameters = 1;
    ++industrial_parameter_saved;
    return 0;
}
