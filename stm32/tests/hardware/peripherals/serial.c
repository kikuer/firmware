#include "common.h"

volatile uint32_t serial_test_ready, serial_test_rx_count, serial_test_tx_count, serial_test_errors, serial_test_status;
volatile uint8_t serial_test_last_byte;

int main(void)
{
    UART_HandleTypeDef uart = {0};
    GPIO_InitTypeDef gpio = {0};
    test_platform_init();
#if defined(SERIAL_UART)
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    gpio.Alternate = GPIO_AF7_USART1;
    uart.Instance = USART1;
#elif defined(SERIAL_RS232)
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_10 | GPIO_PIN_11;
    gpio.Alternate = GPIO_AF7_USART3;
    uart.Instance = USART3;
#elif defined(SERIAL_RS485)
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();
    /* Receive by default; PG8 controls the board transceiver's DE / RE. */
    HAL_GPIO_WritePin(GPIOG, GPIO_PIN_8, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_8;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOG, &gpio);
    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Alternate = GPIO_AF7_USART2;
    uart.Instance = USART2;
#else
#error Select exactly one serial test
#endif
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
#if defined(SERIAL_RS232)
    HAL_GPIO_Init(GPIOB, &gpio);
#else
    HAL_GPIO_Init(GPIOA, &gpio);
#endif
    uart.Init.BaudRate = 115200;
    uart.Init.WordLength = UART_WORDLENGTH_8B;
    uart.Init.StopBits = UART_STOPBITS_1;
    uart.Init.Parity = UART_PARITY_NONE;
    uart.Init.Mode = UART_MODE_TX_RX;
    uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    uart.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&uart) != HAL_OK)
    {
        serial_test_status = 1;
        for (;;)
        {
        }
    }
    serial_test_ready = 1;
    for (;;)
    {
        uint8_t byte;
        HAL_StatusTypeDef status = HAL_UART_Receive(&uart, &byte, 1, 100);
        if (status == HAL_TIMEOUT)
            continue;
        if (status != HAL_OK)
        {
            serial_test_status = 2;
            ++serial_test_errors;
            continue;
        }
        serial_test_last_byte = byte;
        ++serial_test_rx_count;
#if defined(SERIAL_RS485)
        HAL_GPIO_WritePin(GPIOG, GPIO_PIN_8, GPIO_PIN_SET);
#endif
        status = HAL_UART_Transmit(&uart, &byte, 1, 100);
#if defined(SERIAL_RS485)
        /* HAL_UART_Transmit waits for TC, including the final stop bit. */
        HAL_GPIO_WritePin(GPIOG, GPIO_PIN_8, GPIO_PIN_RESET);
#endif
        if (status == HAL_OK)
        {
            serial_test_status = 0;
            ++serial_test_tx_count;
        }
        else
        {
            serial_test_status = 3;
            ++serial_test_errors;
        }
    }
}
