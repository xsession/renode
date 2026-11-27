// TSI0 on the FRDM-KL05Z slider electrodes (TSI0_IN9 PTA13, TSI0_IN8 PTB12): software-triggered scans, a
// touch the runner makes at 0.3 s (count over the out-of-range threshold, TSI interrupt) and a slider
// position the runner sets at 0.6 s (25 % from IN9 towards IN8).
#include "mbed.h"

static volatile int tsi_irqs;
static void tsi_isr()
{
    TSI0->GENCS |= TSI_GENCS_OUTRGF_MASK | TSI_GENCS_EOSF_MASK;
    tsi_irqs++;
}

static int scan(int channel)
{
    TSI0->DATA = TSI_DATA_TSICH(channel) | TSI_DATA_SWTS_MASK;
    while(!(TSI0->GENCS & TSI_GENCS_EOSF_MASK)) {
    }
    TSI0->GENCS |= TSI_GENCS_EOSF_MASK;
    return TSI0->DATA & TSI_DATA_TSICNT_MASK;
}

int main()
{
    SIM->SCGC5 |= SIM_SCGC5_TSI_MASK;
    TSI0->GENCS = TSI_GENCS_TSIEN_MASK | TSI_GENCS_NSCN(10) | TSI_GENCS_PS(3);
    int idle = scan(9);
    printf("idle %d\r\n", idle);
    TSI0->TSHD = TSI_TSHD_THRESH(idle + 200) | TSI_TSHD_THRESL(0);
    NVIC_SetVector(TSI0_IRQn, (uint32_t)tsi_isr);
    NVIC_EnableIRQ(TSI0_IRQn);
    TSI0->GENCS |= TSI_GENCS_TSIIEN_MASK;   // ESOR = 0: out-of-range interrupt
    Timer t;
    t.start();
    int touched = 0;
    while(t.read_ms() < 500 && !touched) {
        touched = scan(9) > idle + 200;
    }
    printf("%s tsi_touch\r\n", touched && tsi_irqs >= 1 ? "PASS" : "FAIL");
    while(t.read_ms() < 700) {
    }
    int a = scan(9) - idle, b = scan(8) - idle;
    int position = a + b > 0 ? 100 * b / (a + b) : -1;
    printf("slider %d %%\r\n", position);
    printf("%s tsi_slider\r\n", position == 25 ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
