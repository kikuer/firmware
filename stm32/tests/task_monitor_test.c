#include "task_monitor.h"
#include <stdint.h>

/* Returns a bit mask of failed cases; can run on a host or an ARM emulator. */
int task_monitor_test(void)
{
    task_monitor_t m;
    int failures = 0;
    task_monitor_init(&m, 0U);
    if (task_monitor_update(&m, 1499U, 0U, 0U, 1500U, 3000U) != 0U) failures |= 1;
    if (task_monitor_update(&m, 1500U, 0U, 0U, 1500U, 3000U) != TASK_MONITOR_LED0_TIMEOUT) failures |= 2;
    if (task_monitor_update(&m, 3000U, 0U, 0U, 1500U, 3000U) !=
        (TASK_MONITOR_LED0_TIMEOUT | TASK_MONITOR_LED1_TIMEOUT)) failures |= 4;
    if (task_monitor_update(&m, 3250U, 1U, 0U, 1500U, 3000U) != TASK_MONITOR_LED1_TIMEOUT) failures |= 8;
    if (task_monitor_update(&m, 3500U, 2U, 1U, 1500U, 3000U) != 0U) failures |= 16;
    task_monitor_init(&m, UINT32_MAX - 499U);
    if (task_monitor_update(&m, 999U, 0U, 0U, 1500U, 3000U) != 0U) failures |= 32;
    if (task_monitor_update(&m, 1000U, 0U, 0U, 1500U, 3000U) != TASK_MONITOR_LED0_TIMEOUT) failures |= 64;
    return failures;
}

#ifdef TASK_MONITOR_TEST_MAIN
int main(void)
{
    return task_monitor_test();
}
#endif
