// LLWU: LLS (SMC STOPM = 3) entered with WFI, woken by the LLWU_P4 pin (PTB0, rising edge, driven by the
// runner at 0.3 s); then by the LPTMR0 module source (a Timeout 20 ms ahead).
#include "mbed.h"

static volatile int llw_irqs;
static volatile uint8_t pin_flags, module_flags;
static void llw_isr()
{
    pin_flags |= LLWU->F1;
    module_flags |= LLWU->F3;
    LLWU->F1 = 0xFF;
    LLWU->ME = 0;   // the module flag clears at its source (the LPTMR ISR runs next)
    llw_irqs++;
}

static volatile int timeouts;
static void on_timeout() { timeouts++; }

static void enter_lls()
{
    SMC->PMPROT = SMC_PMPROT_ALLS_MASK;
    SMC->PMCTRL = SMC_PMCTRL_STOPM(3);
    SCB->SCR = SCB_SCR_SLEEPDEEP_Msk;
    __WFI();
    SCB->SCR = 0;
}

int main()
{
    NVIC_SetVector(LLW_IRQn, (uint32_t)llw_isr);
    NVIC_EnableIRQ(LLW_IRQn);
    LLWU->PE2 = LLWU_PE2_WUPE4(1);     // P4 rising edge
    printf("entering LLS\r\n");
    while(!pin_flags) {
        enter_lls();
    }
    printf("woke: F1 0x%x\r\n", pin_flags);
    printf("%s llwu_pin\r\n", (pin_flags & 0x10) ? "PASS" : "FAIL");
    LLWU->PE2 = 0;
    Timeout timeout;
    timeout.attach_us(&on_timeout, 20000);
    LLWU->ME = LLWU_ME_WUME0_MASK;      // M0: LPTMR0
    while(!timeouts) {
        enter_lls();
    }
    SMC->PMCTRL = 0;
    printf("woke: F3 0x%x\r\n", module_flags);
    printf("%s llwu_module\r\n", (module_flags & 0x01) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
