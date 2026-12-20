#include "common.h"

static uint8_t source[64], destination[64];
volatile uint32_t dma_test_ok, dma_test_errors, dma_test_status;

int main(void)
{
    test_platform_init();
    __HAL_RCC_DMA2_CLK_ENABLE();
    for (;;)
    {
        uint32_t start;
        unsigned i;
        for (i = 0; i < sizeof source; ++i)
        {
            source[i] = (uint8_t)(i ^ dma_test_ok ^ 0xa5U);
            destination[i] = 0;
        }
        DMA2_Stream0->CR &= ~DMA_SxCR_EN;
        start = HAL_GetTick();
        while ((DMA2_Stream0->CR & DMA_SxCR_EN) != 0U && HAL_GetTick() - start < 100U)
        {
        }
        if ((DMA2_Stream0->CR & DMA_SxCR_EN) != 0U)
        {
            dma_test_status = 1;
            ++dma_test_errors;
            break;
        }
        DMA2->LIFCR = DMA_LIFCR_CFEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CTEIF0 | DMA_LIFCR_CHTIF0 | DMA_LIFCR_CTCIF0;
        DMA2_Stream0->PAR = (uint32_t)source;
        DMA2_Stream0->M0AR = (uint32_t)destination;
        DMA2_Stream0->NDTR = sizeof source;
        DMA2_Stream0->FCR = DMA_SxFCR_DMDIS | DMA_SxFCR_FTH;
        DMA2_Stream0->CR = DMA_SxCR_DIR_1 | DMA_SxCR_MINC | DMA_SxCR_PINC;
        DMA2_Stream0->CR |= DMA_SxCR_EN;
        start = HAL_GetTick();
        while (!(DMA2->LISR & (DMA_LISR_TCIF0 | DMA_LISR_TEIF0 | DMA_LISR_FEIF0)) && HAL_GetTick() - start < 100U)
        {
        }
        dma_test_status = 0;
        if (!(DMA2->LISR & DMA_LISR_TCIF0) || (DMA2->LISR & (DMA_LISR_TEIF0 | DMA_LISR_FEIF0)))
            dma_test_status = 2;
        for (i = 0; i < sizeof source; ++i)
            if (source[i] != destination[i])
                dma_test_status = 3;
        if (dma_test_status == 0)
            ++dma_test_ok;
        else
            ++dma_test_errors;
        HAL_Delay(1000);
    }
    for (;;)
    {
    }
}
