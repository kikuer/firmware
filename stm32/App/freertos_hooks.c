#include "freertos_app.h"
#include "FreeRTOS.h"
#include "task.h"

const char * volatile freertos_failure_file;
volatile int freertos_failure_line;
const char * volatile freertos_failed_task;

static void halt_with_interrupts_disabled(void)
{
    __asm volatile ("cpsid i" ::: "memory");
    for (;;) {
        __asm volatile ("nop");
    }
}

void freertos_assert_failed(const char *file, int line)
{
    freertos_failure_file = file;
    freertos_failure_line = line;
    halt_with_interrupts_disabled();
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void)task;
    freertos_failed_task = task_name;
    halt_with_interrupts_disabled();
}
