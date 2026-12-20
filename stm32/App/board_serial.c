#include "board_serial.h"
#include "stm32f4xx_hal.h"

#define RX_SIZE 64U
typedef struct {
    UART_HandleTypeDef uart;
    volatile uint8_t head, tail, transmitting;
    uint8_t data[RX_SIZE];
} serial_port_t;
static serial_port_t ports[BOARD_SERIAL_COUNT];
board_serial_status_t board_serial_status[BOARD_SERIAL_COUNT];

static void serial_irq(board_serial_port_t which)
{
    serial_port_t *p = &ports[which];
    uint32_t sr = p->uart.Instance->SR;
    uint32_t errors = sr & (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE);
    if ((sr & USART_SR_RXNE) || errors) {
        uint8_t byte = (uint8_t)p->uart.Instance->DR; /* SR then DR clears errors. */
        if (errors) ++board_serial_status[which].errors;
        if ((sr & USART_SR_RXNE) && !(errors & (USART_SR_FE | USART_SR_NE | USART_SR_PE))) {
            uint8_t next = (uint8_t)((p->head + 1U) % RX_SIZE);
            ++board_serial_status[which].received;
            if (next == p->tail) ++board_serial_status[which].dropped;
            else { p->data[p->head] = byte; p->head = next; }
        }
    }
}
void USART1_IRQHandler(void) { serial_irq(BOARD_UART); }
#if BOARD_RS232_ENABLE
void USART3_IRQHandler(void) { serial_irq(BOARD_RS232); }
#endif
#if BOARD_RS485_ENABLE
void USART2_IRQHandler(void) { serial_irq(BOARD_RS485); }
#endif

static void init_uart(board_serial_port_t which, USART_TypeDef *instance, IRQn_Type irq)
{
    UART_HandleTypeDef *u = &ports[which].uart;
    u->Instance = instance; u->Init.BaudRate = 115200U;
    u->Init.WordLength = UART_WORDLENGTH_8B; u->Init.StopBits = UART_STOPBITS_1;
    u->Init.Parity = UART_PARITY_NONE; u->Init.Mode = UART_MODE_TX_RX;
    u->Init.HwFlowCtl = UART_HWCONTROL_NONE; u->Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(u) != HAL_OK) { ++board_serial_status[which].errors; return; }
    u->Instance->CR1 |= USART_CR1_RXNEIE | USART_CR1_PEIE;
    u->Instance->CR3 |= USART_CR3_EIE;
    HAL_NVIC_SetPriority(irq, 6U, 0U);
    HAL_NVIC_EnableIRQ(irq);
    board_serial_status[which].ready = 1U;
}

void board_serial_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE(); __HAL_RCC_USART1_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10; gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP; gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH; gpio.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &gpio);
    init_uart(BOARD_UART, USART1, USART1_IRQn);
#if BOARD_RS232_ENABLE
    __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_USART3_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_10 | GPIO_PIN_11; gpio.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOB, &gpio);
    init_uart(BOARD_RS232, USART3, USART3_IRQn);
#endif
#if BOARD_RS485_ENABLE
    __HAL_RCC_GPIOG_CLK_ENABLE(); __HAL_RCC_USART2_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOG, GPIO_PIN_8, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_8; gpio.Mode = GPIO_MODE_OUTPUT_PP; gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOG, &gpio);
    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3; gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP; gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);
    init_uart(BOARD_RS485, USART2, USART2_IRQn);
#endif
}

int board_serial_read(board_serial_port_t which, uint8_t *byte)
{
    if ((unsigned)which >= BOARD_SERIAL_COUNT || !byte || !board_serial_status[which].ready) return 0;
    serial_port_t *p = &ports[which];
    if (p->tail == p->head) return 0;
    *byte = p->data[p->tail];
    p->tail = (uint8_t)((p->tail + 1U) % RX_SIZE);
    return 1;
}

int board_serial_write(board_serial_port_t which, const uint8_t *data, size_t size)
{
    if ((unsigned)which >= BOARD_SERIAL_COUNT || !data || !size || size > 32U ||
        !board_serial_status[which].ready) return 0;
    serial_port_t *p = &ports[which];
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (p->transmitting) { __set_PRIMASK(primask); return 0; }
    p->transmitting = 1U;
    __set_PRIMASK(primask);
#if BOARD_RS485_ENABLE
    if (which == BOARD_RS485) HAL_GPIO_WritePin(GPIOG, GPIO_PIN_8, GPIO_PIN_SET);
#endif
    HAL_StatusTypeDef result = HAL_UART_Transmit(&p->uart, data, (uint16_t)size, 100U);
#if BOARD_RS485_ENABLE
    if (which == BOARD_RS485) HAL_GPIO_WritePin(GPIOG, GPIO_PIN_8, GPIO_PIN_RESET);
#endif
    if (result == HAL_OK) board_serial_status[which].transmitted += (uint32_t)size;
    else ++board_serial_status[which].errors;
    p->transmitting = 0U;
    return result == HAL_OK;
}
