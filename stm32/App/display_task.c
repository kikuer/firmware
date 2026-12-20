#include "display_task.h"
#include "freertos_app.h"
#include "can_service.h"
#include "board_diagnostics.h"
#include "board_reliability.h"
#include "board_serial.h"
#include "industrial_service.h"
#include "lcd.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>
#include <string.h>

#define DISPLAY_ROWS 11U
#define DISPLAY_VALUE_SIZE 16U

volatile uint32_t display_ready, display_refresh_count, display_stack_low_words;

static void draw_page(uint32_t page)
{
    static const char *const main_labels[DISPLAY_ROWS] = {
        "TEMP", "HUMID", "ADC RAW", "CAN", "ALARM", "KEYS", "LEDS",
        "ADC ERR", "DHT ERR", "CAN QUEUED", "UPTIME"};
    static const char *const diagnostic_labels[DISPLAY_ROWS] = {
        "SPI", "SPI ID", "I2C", "EEPROM", "DMA", "TIM3", "IWDG", "EXTI0",
        "UART RX", "RS232", "RS485"};
    const char *const *labels = page ? diagnostic_labels : main_labels;
    LCD_Clear(LCD_BLACK);
    LCD_ShowString(12U, 8U, page ? "BOARD DIAGNOSTICS" : "DEVICE MONITOR", LCD_CYAN, LCD_BLACK, 2U);
    LCD_FillRect(10U, 29U, 300U, 2U, LCD_BLUE);
    for (unsigned i = 0; i < DISPLAY_ROWS; ++i)
        LCD_ShowString(12U, (uint16_t)(35U + i * 18U), labels[i], LCD_YELLOW, LCD_BLACK, 2U);
}

void display_task(void *argument)
{
    char previous[DISPLAY_ROWS][DISPLAY_VALUE_SIZE] = {{0}};
    uint32_t page = 0U, last_up_presses = 0U;
    (void)argument;
    if (!LCD_Init())
    {
        display_ready = 2U; /* Unknown controller; other tasks continue. */
        for (;;)
            vTaskSuspend(NULL);
    }
    draw_page(page);
    display_ready = 1U;
    for (;;)
    {
        char values[DISPLAY_ROWS][DISPLAY_VALUE_SIZE];
        uint32_t adc, adc_valid, adc_errors, dht_valid, temp, humid, dht_errors;
        uint32_t can_ready, bus_off, can_queued, faults, keys, led0, led1, up_presses;
        uint32_t spi_ok, i2c_ok, dma_ok, dma_errors, cycles, timer_ticks, wdg_ready, wdg_reset, edges;
        uint32_t uart_rx, rs232_ready, rs485_ready;
        uint8_t id[3];
        taskENTER_CRITICAL();
        adc = freertos_adc_raw;
        adc_valid = freertos_adc_valid;
        adc_errors = freertos_adc_error_count;
        dht_valid = freertos_dht_valid;
        temp = freertos_dht_temperature_tenths;
        humid = freertos_dht_humidity_tenths;
        dht_errors = freertos_dht_error_count;
        can_ready = can_service_ready;
        bus_off = can_service_bus_off;
        can_queued = can_service_telemetry_queued;
        faults = industrial_fault_mask;
        keys = freertos_key_stable_mask;
        led0 = freertos_led0_count & 1U;
        led1 = freertos_led1_count & 1U;
        up_presses = freertos_key_press_count[3];
        spi_ok = board_spi_ok; i2c_ok = board_i2c_ok; dma_ok = board_dma_ok;
        dma_errors = board_dma_errors; cycles = board_diag_cycles; timer_ticks = board_timer_ticks;
        wdg_ready = board_watchdog_ready; wdg_reset = board_watchdog_reset; edges = board_key_up_edges;
        uart_rx = board_serial_status[BOARD_UART].received;
        rs232_ready = board_serial_status[BOARD_RS232].ready; rs485_ready = board_serial_status[BOARD_RS485].ready;
        id[0] = board_spi_jedec[0]; id[1] = board_spi_jedec[1]; id[2] = board_spi_jedec[2];
        taskEXIT_CRITICAL();
        if (up_presses != last_up_presses) {
            page ^= (up_presses - last_up_presses) & 1U;
            last_up_presses = up_presses;
            draw_page(page);
            memset(previous, 0, sizeof previous);
        }
        if (page) {
            (void)snprintf(values[0], DISPLAY_VALUE_SIZE, "%s", !cycles ? "WAIT" : spi_ok ? "OK" : "ERROR");
            (void)snprintf(values[1], DISPLAY_VALUE_SIZE, "%02X%02X%02X", (unsigned)id[0], (unsigned)id[1], (unsigned)id[2]);
            (void)snprintf(values[2], DISPLAY_VALUE_SIZE, "%s", !cycles ? "WAIT" : i2c_ok ? "OK" : "ERROR");
            (void)snprintf(values[3], DISPLAY_VALUE_SIZE, "%s", i2c_ok ? "READ OK" : "INVALID");
            (void)snprintf(values[4], DISPLAY_VALUE_SIZE, "%s", dma_ok ? "OK" : dma_errors ? "ERROR" : "WAIT");
            (void)snprintf(values[5], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)timer_ticks);
            (void)snprintf(values[6], DISPLAY_VALUE_SIZE, "%s R%lu", wdg_ready ? "ON" : "ERROR", (unsigned long)wdg_reset);
            (void)snprintf(values[7], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)edges);
            (void)snprintf(values[8], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)uart_rx);
            (void)snprintf(values[9], DISPLAY_VALUE_SIZE, "%s", rs232_ready ? "READY" : "DISABLED");
            (void)snprintf(values[10], DISPLAY_VALUE_SIZE, "%s", rs485_ready ? "READY" : "DISABLED");
        } else {
        if (dht_valid)
        {
            (void)snprintf(values[0], DISPLAY_VALUE_SIZE, "%lu.%lu C", (unsigned long)(temp / 10U), (unsigned long)(temp % 10U));
            (void)snprintf(values[1], DISPLAY_VALUE_SIZE, "%lu.%lu %%", (unsigned long)(humid / 10U), (unsigned long)(humid % 10U));
        }
        else
        {
            (void)snprintf(values[0], DISPLAY_VALUE_SIZE, "INVALID");
            (void)snprintf(values[1], DISPLAY_VALUE_SIZE, "INVALID");
        }
        if (adc_valid)
            (void)snprintf(values[2], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)adc);
        else
            (void)snprintf(values[2], DISPLAY_VALUE_SIZE, "INVALID");
        (void)snprintf(values[3], DISPLAY_VALUE_SIZE, "%s", !can_ready ? "INIT" : bus_off ? "BUS OFF"
                                                                                          : "READY");
        (void)snprintf(values[4], DISPLAY_VALUE_SIZE, "0X%lX", (unsigned long)faults);
        (void)snprintf(values[5], DISPLAY_VALUE_SIZE, "0X%lX", (unsigned long)keys);
        (void)snprintf(values[6], DISPLAY_VALUE_SIZE, "R%lu G%lu", (unsigned long)led0, (unsigned long)led1);
        (void)snprintf(values[7], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)adc_errors);
        (void)snprintf(values[8], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)dht_errors);
        (void)snprintf(values[9], DISPLAY_VALUE_SIZE, "%lu", (unsigned long)can_queued);
        (void)snprintf(values[10], DISPLAY_VALUE_SIZE, "%lu S", (unsigned long)(xTaskGetTickCount() / configTICK_RATE_HZ));
        }
        for (unsigned i = 0; i < DISPLAY_ROWS; ++i)
        {
            if (strcmp(previous[i], values[i]) != 0)
            {
                const uint16_t y = (uint16_t)(35U + i * 18U);
                LCD_FillRect(144U, y, 176U, 16U, LCD_BLACK);
                LCD_ShowString(144U, y, values[i], LCD_WHITE, LCD_BLACK, 2U);
                (void)snprintf(previous[i], DISPLAY_VALUE_SIZE, "%s", values[i]);
            }
        }
        ++display_refresh_count;
        display_stack_low_words = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}
