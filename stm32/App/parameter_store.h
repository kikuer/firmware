#ifndef INDUSTRIAL_PARAMETER_STORE_H
#define INDUSTRIAL_PARAMETER_STORE_H
#include <stdint.h>

#define PARAMETER_FLASH_BASE 0x08010000u
#define PARAMETER_FLASH_SIZE 0x00010000u
#define PARAMETER_DEFAULT_TEMP_TENTHS 350u
#define PARAMETER_DEFAULT_TIMEOUT_SECONDS 5u
typedef struct { uint16_t temperature_tenths, timeout_seconds; } parameters_t;
typedef struct {
    int (*read_word)(uint32_t address, uint32_t *word);
    int (*write_word)(uint32_t address, uint32_t word);
} parameter_storage_t;
int parameters_valid(parameters_t value);
/* Loads last committed valid record or defaults. Returns 1 if a record was found. */
int parameters_load(const parameter_storage_t *storage, parameters_t *out);
/* Appends a verified record; no erase and no change to old records. */
int parameters_save(const parameter_storage_t *storage, parameters_t value);
#endif
