#ifndef INDUSTRIAL_DISPLAY_TASK_H
#define INDUSTRIAL_DISPLAY_TASK_H
#include <stdint.h>
void display_task(void *argument);
extern volatile uint32_t display_ready, display_refresh_count, display_stack_low_words;
#endif
