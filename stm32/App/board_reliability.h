#ifndef INDUSTRIAL_BOARD_RELIABILITY_H
#define INDUSTRIAL_BOARD_RELIABILITY_H
#include <stdint.h>
void board_reliability_init(void);
int board_watchdog_start(void);
void board_watchdog_refresh(void);
extern volatile uint32_t board_timer_ticks, board_key_up_edges;
extern volatile uint32_t board_watchdog_ready, board_watchdog_feeds, board_watchdog_reset, board_watchdog_error;
#endif
