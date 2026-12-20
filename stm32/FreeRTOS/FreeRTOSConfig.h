#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stdint.h>

/* Updated by the board clock initialization before the scheduler starts. */
extern uint32_t SystemCoreClock;
void freertos_assert_failed(const char *file, int line);
void industrial_runtime_configure(void);
uint32_t industrial_runtime_counter(void);

#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configCPU_CLOCK_HZ                      (SystemCoreClock)
#define configTICK_RATE_HZ                      1000U
#define configMAX_PRIORITIES                    8
#define configMINIMAL_STACK_SIZE                128U
#define configMAX_TASK_NAME_LEN                  16
#define configUSE_16_BIT_TICKS                  0
#define configIDLE_SHOULD_YIELD                 1

/* Allocate all kernel objects and stacks explicitly, with static lifetime. */
#define configSUPPORT_STATIC_ALLOCATION          1
#define configSUPPORT_DYNAMIC_ALLOCATION         0
#define configKERNEL_PROVIDED_STATIC_MEMORY     1
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configCHECK_FOR_STACK_OVERFLOW          2
#define configUSE_MALLOC_FAILED_HOOK            0
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             1
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_TRACE_FACILITY                1
#define configGENERATE_RUN_TIME_STATS           1
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS() industrial_runtime_configure()
#define portGET_RUN_TIME_COUNTER_VALUE() industrial_runtime_counter()
#define INCLUDE_xTaskGetIdleTaskHandle           1

#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY              2
#define configTIMER_QUEUE_LENGTH               8
#define configTIMER_TASK_STACK_DEPTH           256U

/* STM32F407 implements four priority bits. CMSIS priorities are unshifted. */
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY 15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5
#define configKERNEL_INTERRUPT_PRIORITY \
    (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))

#define configASSERT(condition) \
    do { if (!(condition)) { freertos_assert_failed(__FILE__, __LINE__); } } while (0)

#define INCLUDE_vTaskDelay                     1
#define INCLUDE_xTaskDelayUntil                1
#define INCLUDE_vTaskSuspend                   1
#define INCLUDE_xTaskGetSchedulerState         1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetCurrentTaskHandle      1
#define INCLUDE_xTimerPendFunctionCall         1

/* Bind the port directly to the names expected in the startup vector table. */
#define vPortSVCHandler    SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler SysTick_Handler

#endif
