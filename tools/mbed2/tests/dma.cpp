// DMA with DMAMUX0: a software-started 32-bit memory copy with the channel 0 interrupt (EINT), then UART0
// transmit DMA (source 3, cycle steal, D_REQ) sending a line to the console.
#include "mbed.h"

static volatile int dma0_done;
static void dma0_isr()
{
    DMA0->DMA[0].DSR_BCR = DMA_DSR_BCR_DONE_MASK;
    dma0_done++;
}

static uint32_t src[16], dst[16];
static const char msg[] = "dma uart ok\r\n";

int main()
{
    SIM->SCGC6 |= SIM_SCGC6_DMAMUX_MASK;
    SIM->SCGC7 |= SIM_SCGC7_DMA_MASK;
    for(int i = 0; i < 16; i++) {
        src[i] = 0x11111111u * (i + 1);
    }
    NVIC_SetVector(DMA0_IRQn, (uint32_t)dma0_isr);
    NVIC_EnableIRQ(DMA0_IRQn);
    DMA0->DMA[0].SAR = (uint32_t)src;
    DMA0->DMA[0].DAR = (uint32_t)dst;
    DMA0->DMA[0].DSR_BCR = sizeof(src);
    DMA0->DMA[0].DCR = DMA_DCR_EINT_MASK | DMA_DCR_SINC_MASK | DMA_DCR_DINC_MASK |
                       DMA_DCR_SSIZE(0) | DMA_DCR_DSIZE(0) | DMA_DCR_START_MASK;
    while(!dma0_done) {
    }
    int ok = memcmp(src, dst, sizeof(src)) == 0;
    printf("%s dma_copy\r\n", ok && dma0_done == 1 ? "PASS" : "FAIL");

    // UART0 TX through DMA channel 1
    DMAMUX0->CHCFG[1] = 0;
    DMA0->DMA[1].SAR = (uint32_t)msg;
    DMA0->DMA[1].DAR = (uint32_t)&UART0->D;
    DMA0->DMA[1].DSR_BCR = sizeof(msg) - 1;
    DMA0->DMA[1].DCR = DMA_DCR_ERQ_MASK | DMA_DCR_CS_MASK | DMA_DCR_SINC_MASK | DMA_DCR_SSIZE(1) |
                       DMA_DCR_DSIZE(1) | DMA_DCR_D_REQ_MASK;
    DMAMUX0->CHCFG[1] = DMAMUX_CHCFG_ENBL_MASK | DMAMUX_CHCFG_SOURCE(3);
    UART0->C5 |= UART0_C5_TDMAE_MASK;
    while(!(DMA0->DMA[1].DSR_BCR & DMA_DSR_BCR_DONE_MASK)) {
    }
    UART0->C5 &= ~UART0_C5_TDMAE_MASK;
    printf("%s dma_uart\r\n", (DMA0->DMA[1].DCR & DMA_DCR_ERQ_MASK) == 0 ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
