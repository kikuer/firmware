#include "freertos_app.h"
#include "led.h"
#include "beep.h"
#include "key.h"
#include "key_debounce.h"
#include "sensor_adc.h"
#include "dht11.h"
#include "can_service.h"
#include "display_task.h"
#include "board_reliability.h"
#include "board_diagnostics.h"
#include "industrial_service.h"
#include "FreeRTOS.h"
#include "task.h"

#define LED_TASK_STACK_WORDS 256U
#define MONITOR_STACK_WORDS 256U
#define KEY_TASK_STACK_WORDS 256U
#define SENSOR_TASK_STACK_WORDS 256U
#define CAN_TASK_STACK_WORDS 256U
#define DHT_TASK_STACK_WORDS 256U
#define DISPLAY_TASK_STACK_WORDS 768U
#define DIAGNOSTICS_TASK_STACK_WORDS 512U
#define LED_TASK_PRIORITY 1U
#define MONITOR_TASK_PRIORITY 2U
#define MONITOR_PERIOD_MS 250U
#define LED0_TIMEOUT_MS 1500U
#define LED1_TIMEOUT_MS 3000U
#define KEY_SCAN_PERIOD_MS 10U
#define SENSOR_PERIOD_MS 100U
#define CAN_POLL_PERIOD_MS 10U

volatile uint32_t freertos_led0_count;
volatile uint32_t freertos_led1_count;
volatile uint32_t freertos_monitor_count;
volatile uint32_t freertos_monitor_fault_mask;
volatile uint32_t freertos_key_stable_mask;
volatile uint32_t freertos_key_last_event;
volatile uint32_t freertos_key_event_count;
volatile uint32_t freertos_key_press_count[4];
volatile uint32_t freertos_adc_raw;
volatile uint32_t freertos_adc_valid;
volatile uint32_t freertos_adc_success_count;
volatile uint32_t freertos_adc_error_count;
volatile sensor_adc_status_t freertos_adc_status = SENSOR_ADC_INIT_ERROR;
volatile dht11_status_t freertos_dht_status;
volatile uint32_t freertos_dht_valid, freertos_dht_success_count, freertos_dht_error_count;
volatile uint32_t freertos_dht_temperature_tenths, freertos_dht_humidity_tenths;
volatile uint32_t freertos_dht_reason_counts[6];
volatile uint32_t freertos_can_count;

static StaticTask_t led0_tcb, led1_tcb, monitor_tcb, key_tcb, sensor_tcb, can_tcb;
static StackType_t led0_stack[LED_TASK_STACK_WORDS];
static StackType_t led1_stack[LED_TASK_STACK_WORDS];
static StackType_t monitor_stack[MONITOR_STACK_WORDS];
static StackType_t key_stack[KEY_TASK_STACK_WORDS];
static StackType_t sensor_stack[SENSOR_TASK_STACK_WORDS];
static StackType_t can_stack[CAN_TASK_STACK_WORDS];
static StaticTask_t dht_tcb;
static StackType_t dht_stack[DHT_TASK_STACK_WORDS];
static StaticTask_t display_tcb;
static StackType_t display_stack[DISPLAY_TASK_STACK_WORDS];
static StaticTask_t diagnostics_tcb;
static StackType_t diagnostics_stack[DIAGNOSTICS_TASK_STACK_WORDS];

static void dht_task(void *argument)
{
    (void)argument;
    freertos_dht_status = dht11_init();
    if (freertos_dht_status != DHT11_OK) {
        ++freertos_dht_error_count;
        if ((unsigned)freertos_dht_status < 6U) ++freertos_dht_reason_counts[freertos_dht_status];
        for (;;) vTaskSuspend(NULL);
    }
    vTaskDelay(pdMS_TO_TICKS(2000U));
    for (;;) {
        uint8_t raw[5];
        dht11_start();
        vTaskDelay(pdMS_TO_TICKS(25U));
        dht11_status_t status = dht11_finish(raw);
        if (status == DHT11_OK && (raw[0] > 100U || (raw[0] == 100U && raw[1] != 0U) ||
                                   raw[1] > 9U || raw[2] > 80U || raw[3] > 9U)) {
            status = DHT11_RANGE_ERROR;
        }
        taskENTER_CRITICAL();
        freertos_dht_status = status;
        if (status == DHT11_OK) {
            freertos_dht_humidity_tenths = raw[0] * 10U + raw[1];
            freertos_dht_temperature_tenths = raw[2] * 10U + raw[3];
            freertos_dht_valid = 1U;
            ++freertos_dht_success_count;
        } else {
            freertos_dht_valid = 0U;
            ++freertos_dht_error_count;
            if ((unsigned)status < 6U) ++freertos_dht_reason_counts[status];
        }
        taskEXIT_CRITICAL();
        vTaskDelay(pdMS_TO_TICKS(2000U));
    }
}

static void can_task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    (void)argument;
    while (!can_service_init()) vTaskDelay(pdMS_TO_TICKS(1000U));
    last_wake = xTaskGetTickCount();
    for (;;)
    {
        uint32_t raw, valid, dht_valid, temperature, humidity;
        taskENTER_CRITICAL(); //进入临界区读取 ADC 数据
        raw = freertos_adc_raw;
        valid = freertos_adc_valid;
        dht_valid = freertos_dht_valid;
        temperature = freertos_dht_temperature_tenths;
        humidity = freertos_dht_humidity_tenths;
        taskEXIT_CRITICAL();
        can_service_poll((uint16_t)raw, valid, (uint16_t)temperature, (uint16_t)humidity, dht_valid);
        ++freertos_can_count;
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(CAN_POLL_PERIOD_MS));
    }
}

static void sensor_task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    (void)argument;
    freertos_adc_status = sensor_adc_init();
    if (freertos_adc_status != SENSOR_ADC_OK)
    {
        ++freertos_adc_error_count;
        for (;;) vTaskSuspend(NULL);
    }
    for (;;)
    {
        uint16_t raw;
        sensor_adc_status_t status = sensor_adc_read(&raw);
        taskENTER_CRITICAL();
        freertos_adc_status = status;
        if (status == SENSOR_ADC_OK)
        {
            freertos_adc_raw = raw;
            freertos_adc_valid = 1U;
            ++freertos_adc_success_count;
        }
        else
        {
            freertos_adc_valid = 0U;
            ++freertos_adc_error_count;
        }
        taskEXIT_CRITICAL();
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}

static void key_task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    key_debounce_t debounce;
    (void)argument;
    key_debounce_init(&debounce);
    for (;;)
    {
        const uint32_t events = key_debounce_update(&debounce, key_read_pressed());
        freertos_key_stable_mask = debounce.stable;
        if (events != 0U)
        {
            freertos_key_last_event = events;
            for (unsigned i = 0; i < 4U; ++i)
            {
                if ((events & (1U << i)) != 0U) ++freertos_key_press_count[i];
            }
            ++freertos_key_event_count;
        }
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(KEY_SCAN_PERIOD_MS));
    }
}

static void led0_task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    (void)argument;
    for (;;)
    {
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(500U));
        led_toggle(LED_0);
        ++freertos_led0_count;
    }
}

static void led1_task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    (void)argument;
    for (;;)
    {
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000U));
        led_toggle(LED_1);
        ++freertos_led1_count;
    }
}

static void monitor_task(void *argument)
{
    TickType_t last_wake = xTaskGetTickCount();
    task_monitor_t monitor;
    uint32_t last_key_event_count = 0U;
    uint32_t last_timer_ticks = board_timer_ticks;
    uint32_t timer_stall_cycles = 0U;
    uint32_t last_can_count = freertos_can_count;
    TickType_t last_can_tick = last_wake;
    (void)argument;
    task_monitor_init(&monitor, (uint32_t)last_wake);
    (void)board_watchdog_start();
    for (;;)
    {
        /* One aligned 32-bit writer per counter on this single-core MCU. */
        freertos_monitor_fault_mask = task_monitor_update(&monitor,
                                                          (uint32_t)xTaskGetTickCount(), freertos_led0_count,
                                                          freertos_led1_count, pdMS_TO_TICKS(LED0_TIMEOUT_MS),
                                                          pdMS_TO_TICKS(LED1_TIMEOUT_MS));
        if (board_timer_ticks == last_timer_ticks) ++timer_stall_cycles;
        else timer_stall_cycles = 0U;
        last_timer_ticks = board_timer_ticks;
        if (freertos_can_count != last_can_count) { last_can_count = freertos_can_count; last_can_tick = xTaskGetTickCount(); }
        if (freertos_monitor_fault_mask == 0U && timer_stall_cycles < 4U &&
            (!can_service_ready || (TickType_t)(xTaskGetTickCount() - last_can_tick) < pdMS_TO_TICKS(3000U)))
            board_watchdog_refresh();
        /* Only the monitor owns the buzzer: faults override the key chirp. */
        const uint32_t key_count = freertos_key_event_count;
        const uint32_t key_feedback = key_count != last_key_event_count;
        last_key_event_count = key_count;
        if (freertos_monitor_fault_mask != 0U || key_feedback != 0U)
        {
            beep_on();
        }
        else
        {
            beep_off();
        }
        ++freertos_monitor_count;
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(MONITOR_PERIOD_MS));
    }
}

void freertos_app_start(void)
{
    TaskHandle_t task;
    task = xTaskCreateStatic(led0_task, "led0", LED_TASK_STACK_WORDS,
                             NULL, LED_TASK_PRIORITY, led0_stack, &led0_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(led1_task, "led1", LED_TASK_STACK_WORDS,
                             NULL, LED_TASK_PRIORITY, led1_stack, &led1_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(monitor_task, "monitor", MONITOR_STACK_WORDS,
                             NULL, MONITOR_TASK_PRIORITY, monitor_stack, &monitor_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(key_task, "key", KEY_TASK_STACK_WORDS,
                             NULL, LED_TASK_PRIORITY, key_stack, &key_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(sensor_task, "sensor", SENSOR_TASK_STACK_WORDS,
                             NULL, LED_TASK_PRIORITY, sensor_stack, &sensor_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(can_task, "can", CAN_TASK_STACK_WORDS,
                             NULL, LED_TASK_PRIORITY, can_stack, &can_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(dht_task, "dht11", DHT_TASK_STACK_WORDS,
                             NULL, 3U, dht_stack, &dht_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(display_task, "display", DISPLAY_TASK_STACK_WORDS,
                             NULL, 0U, display_stack, &display_tcb);
    configASSERT(task != NULL);
    task = xTaskCreateStatic(board_diagnostics_task, "diagnostics", DIAGNOSTICS_TASK_STACK_WORDS,
                             NULL, 0U, diagnostics_stack, &diagnostics_tcb);
    configASSERT(task != NULL);
    vTaskStartScheduler();
    freertos_assert_failed(__FILE__, __LINE__);
}
