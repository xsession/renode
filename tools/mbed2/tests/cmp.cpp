// CMP0: IN0 (1.2 V from the runner) against the 6-bit DAC (1.65 V, then 0.825 V): COUT and the rising-edge
// flag/interrupt; then IN3 (the 12-bit DAC0 at 2.0 V) against the 6-bit DAC.
#include "mbed.h"

static volatile int cmp_irqs;
static void cmp_isr()
{
    CMP0->SCR |= CMP_SCR_CFR_MASK | CMP_SCR_CFF_MASK;
    cmp_irqs++;
}

int main()
{
    SIM->SCGC4 |= SIM_SCGC4_CMP_MASK;
    NVIC_SetVector(CMP0_IRQn, (uint32_t)cmp_isr);
    NVIC_EnableIRQ(CMP0_IRQn);
    CMP0->DACCR = CMP_DACCR_DACEN_MASK | CMP_DACCR_VOSEL(31);          // 3.3 V * 32 / 64
    CMP0->MUXCR = CMP_MUXCR_PSEL(0) | CMP_MUXCR_MSEL(7);
    CMP0->CR1 = CMP_CR1_EN_MASK;
    CMP0->SCR = CMP_SCR_IER_MASK;
    int low = CMP0->SCR & CMP_SCR_COUT_MASK;
    CMP0->DACCR = CMP_DACCR_DACEN_MASK | CMP_DACCR_VOSEL(15);          // 0.825 V
    int high = CMP0->SCR & CMP_SCR_COUT_MASK;
    printf("COUT %d -> %d, irqs %d\r\n", low, high, cmp_irqs);
    printf("%s cmp\r\n", (!low && high && cmp_irqs == 1) ? "PASS" : "FAIL");
    AnalogOut dac(PTB1);
    dac.write(2.0f / 3.3f);
    CMP0->DACCR = CMP_DACCR_DACEN_MASK | CMP_DACCR_VOSEL(31);          // 1.65 V
    CMP0->MUXCR = CMP_MUXCR_PSEL(3) | CMP_MUXCR_MSEL(7);
    int dac_high = CMP0->SCR & CMP_SCR_COUT_MASK;
    printf("%s cmp_dac\r\n", dac_high ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
