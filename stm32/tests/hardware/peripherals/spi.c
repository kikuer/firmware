#include "common.h"

volatile uint32_t spi_test_ok, spi_test_errors, spi_test_status;
volatile uint8_t spi_test_jedec[3];

int main(void)
{
    SPI_HandleTypeDef spi = {0};
    GPIO_InitTypeDef gpio = {0};
    const uint8_t tx[4] = {0x9f, 0xff, 0xff, 0xff};
    uint8_t rx[4];
    test_platform_init();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_SPI1_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
    gpio.Pin = GPIO_PIN_14; gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL; gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5;
    gpio.Mode = GPIO_MODE_AF_PP; gpio.Pull = GPIO_PULLUP; gpio.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOB, &gpio);
    spi.Instance = SPI1; spi.Init.Mode = SPI_MODE_MASTER;
    spi.Init.Direction = SPI_DIRECTION_2LINES; spi.Init.DataSize = SPI_DATASIZE_8BIT;
    spi.Init.CLKPolarity = SPI_POLARITY_HIGH; spi.Init.CLKPhase = SPI_PHASE_2EDGE;
    spi.Init.NSS = SPI_NSS_SOFT; spi.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_64;
    spi.Init.FirstBit = SPI_FIRSTBIT_MSB; spi.Init.TIMode = SPI_TIMODE_DISABLE;
    spi.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE; spi.Init.CRCPolynomial = 7;
    if (HAL_SPI_Init(&spi) != HAL_OK) { spi_test_status = 1; for (;;) { } }
    for (;;) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);
        HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(&spi, (uint8_t *)tx, rx, 4, 100);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
        if (status == HAL_OK && rx[1] != 0 && rx[1] != 0xff && rx[2] != 0xff && rx[3] != 0xff) {
            spi_test_jedec[0] = rx[1]; spi_test_jedec[1] = rx[2]; spi_test_jedec[2] = rx[3];
            spi_test_status = 0; ++spi_test_ok;
        } else { spi_test_status = 2; ++spi_test_errors; }
        HAL_Delay(1000);
    }
}
