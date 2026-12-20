#ifndef INDUSTRIAL_BOARD_DIAGNOSTICS_H
#define INDUSTRIAL_BOARD_DIAGNOSTICS_H
#include <stdint.h>
void board_diagnostics_task(void *argument);
extern volatile uint32_t board_spi_ok, board_spi_errors, board_i2c_ok, board_i2c_errors;
extern volatile uint32_t board_dma_ok, board_dma_errors, board_diag_cycles;
extern volatile uint8_t board_spi_jedec[3], board_eeprom_sample;
extern volatile uint32_t board_cpu_busy_permille, board_stack_min_words, board_task_count, board_stats_samples;
#endif
