#include "board_diagnostics.h"
#include "board_serial.h"
#include "stm32f4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"

volatile uint32_t board_spi_ok, board_spi_errors, board_i2c_ok, board_i2c_errors;
volatile uint32_t board_dma_ok, board_dma_errors, board_diag_cycles;
volatile uint8_t board_spi_jedec[3], board_eeprom_sample;
volatile uint32_t board_cpu_busy_permille = 0xffffu, board_stack_min_words = 0xffffu, board_task_count, board_stats_samples;
/* Kept globally for debugger inspection of task names, states, runtime and stack. */
TaskStatus_t board_task_snapshot[12];
static SPI_HandleTypeDef spi;
static I2C_HandleTypeDef i2c;
static uint8_t spi_initialized, i2c_initialized;
static uint8_t dma_source[64], dma_destination[64];
static uint32_t previous_total, previous_idle;
static uint8_t have_runtime_sample;

static void sample_tasks(void)
{
    uint32_t total = 0, idle = 0, minimum = 0xffffffffu;
    UBaseType_t count = uxTaskGetSystemState(board_task_snapshot, 12u, &total);
    if (count == 0u) { board_cpu_busy_permille = 0xffffu; return; }
    TaskHandle_t idle_handle = xTaskGetIdleTaskHandle();
    int idle_found = 0;
    for (UBaseType_t i = 0; i < count; ++i) {
        if (board_task_snapshot[i].xHandle == idle_handle) { idle = board_task_snapshot[i].ulRunTimeCounter; idle_found = 1; }
        if (board_task_snapshot[i].usStackHighWaterMark < minimum) minimum = board_task_snapshot[i].usStackHighWaterMark;
    }
    if (idle_found && have_runtime_sample) {
        uint32_t elapsed = total - previous_total, idle_elapsed = idle - previous_idle;
        if (elapsed && idle_elapsed <= elapsed)
            board_cpu_busy_permille = 1000u - (uint32_t)(((uint64_t)idle_elapsed * 1000u) / elapsed);
        else board_cpu_busy_permille = 0xffffu;
    }
    previous_total = total; previous_idle = idle; have_runtime_sample = idle_found;
    board_stack_min_words = minimum; board_task_count = (uint32_t)count; ++board_stats_samples;
}

static int init_storage(void)
{
    GPIO_InitTypeDef gpio = {0};
    int ok = 1;
    __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_SPI1_CLK_ENABLE(); __HAL_RCC_I2C1_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
    gpio.Pin = GPIO_PIN_14; gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL; gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5; gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP; gpio.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin = GPIO_PIN_8 | GPIO_PIN_9; gpio.Mode = GPIO_MODE_AF_OD;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH; gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio);
    spi.Instance = SPI1; spi.Init.Mode = SPI_MODE_MASTER; spi.Init.Direction = SPI_DIRECTION_2LINES;
    spi.Init.DataSize = SPI_DATASIZE_8BIT; spi.Init.CLKPolarity = SPI_POLARITY_HIGH;
    spi.Init.CLKPhase = SPI_PHASE_2EDGE; spi.Init.NSS = SPI_NSS_SOFT;
    spi.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_64; spi.Init.FirstBit = SPI_FIRSTBIT_MSB;
    spi.Init.TIMode = SPI_TIMODE_DISABLE; spi.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    spi.Init.CRCPolynomial = 7;
    if (HAL_SPI_Init(&spi) != HAL_OK) { ++board_spi_errors; ok = 0; }
    else spi_initialized = 1U;
    i2c.Instance = I2C1; i2c.Init.ClockSpeed = 100000U; i2c.Init.DutyCycle = I2C_DUTYCYCLE_2;
    i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT; i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE; i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&i2c) != HAL_OK) { ++board_i2c_errors; ok = 0; }
    else i2c_initialized = 1U;
    return ok;
}

static void read_storage(void)
{
    uint8_t tx[4] = {0x9f, 0xff, 0xff, 0xff}, rx[4], value;
    if (spi_initialized) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);
        HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(&spi, tx, rx, 4U, 100U);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
        if (status == HAL_OK && rx[1] != 0U && rx[1] != 0xffU && rx[2] != 0xffU && rx[3] != 0xffU) {
            board_spi_jedec[0] = rx[1]; board_spi_jedec[1] = rx[2]; board_spi_jedec[2] = rx[3];
            board_spi_ok = 1U;
        } else { board_spi_ok = 0U; ++board_spi_errors; }
    }
    /* The current-address read does not write any EEPROM cell. */
    if (!i2c_initialized) return;
    if (HAL_I2C_Master_Receive(&i2c, 0x50U << 1, &value, 1U, 100U) == HAL_OK) {
        board_eeprom_sample = value; board_i2c_ok = 1U;
    } else { board_i2c_ok = 0U; ++board_i2c_errors; }
}

static void test_dma(void)
{
    uint32_t start;
    __HAL_RCC_DMA2_CLK_ENABLE();
    for (unsigned i = 0; i < sizeof dma_source; ++i) {
        dma_source[i] = (uint8_t)(i ^ 0xa5U); dma_destination[i] = 0U;
    }
    DMA2_Stream0->CR &= ~DMA_SxCR_EN;
    start = HAL_GetTick();
    while ((DMA2_Stream0->CR & DMA_SxCR_EN) != 0U) {
        if ((uint32_t)(HAL_GetTick() - start) >= 100U) { ++board_dma_errors; return; }
    }
    DMA2->LIFCR = DMA_LIFCR_CFEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CTEIF0 | DMA_LIFCR_CHTIF0 | DMA_LIFCR_CTCIF0;
    DMA2_Stream0->PAR = (uint32_t)dma_source; DMA2_Stream0->M0AR = (uint32_t)dma_destination;
    DMA2_Stream0->NDTR = sizeof dma_source; DMA2_Stream0->FCR = DMA_SxFCR_DMDIS | DMA_SxFCR_FTH;
    DMA2_Stream0->CR = DMA_SxCR_DIR_1 | DMA_SxCR_MINC | DMA_SxCR_PINC | DMA_SxCR_EN;
    start = HAL_GetTick();
    while (!(DMA2->LISR & (DMA_LISR_TCIF0 | DMA_LISR_TEIF0 | DMA_LISR_FEIF0))) {
        if ((uint32_t)(HAL_GetTick() - start) >= 100U) { ++board_dma_errors; goto stop; }
    }
    if (!(DMA2->LISR & DMA_LISR_TCIF0) || (DMA2->LISR & (DMA_LISR_TEIF0 | DMA_LISR_FEIF0))) {
        ++board_dma_errors; goto stop;
    }
    for (unsigned i = 0; i < sizeof dma_source; ++i) {
        if (dma_destination[i] != dma_source[i]) { ++board_dma_errors; goto stop; }
    }
    board_dma_ok = 1U;
stop:
    DMA2_Stream0->CR &= ~DMA_SxCR_EN;
}

void board_diagnostics_task(void *argument)
{
    (void)argument;
    board_serial_init();
    test_dma();
    (void)init_storage();
    for (;;) {
        read_storage();
        sample_tasks();
        ++board_diag_cycles;
        vTaskDelay(pdMS_TO_TICKS(10000U));
    }
}
