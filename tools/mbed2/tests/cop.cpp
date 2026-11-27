// mbed-build: -Wl,--wrap,SystemInit
// COP watchdog: SystemInit is replaced so the COP keeps its reset setting (1024 ms on the 1 kHz LPO). The
// first boot services it for 1.5 s, then stops; the COP resets the chip and the second boot finds WDOG in
// RCM_SRS0.
#include "mbed.h"

extern "C" void __wrap_SystemInit(void)
{
    // FEI at the reset clock, COP left running; SystemCoreClock must match it for the us_ticker
    SystemCoreClockUpdate();
}

int main()
{
    unsigned srs0 = RCM->SRS0;
    printf("boot, SRS0 0x%x\r\n", srs0);
    if(srs0 & RCM_SRS0_WDOG_MASK) {
        SIM->COPC = 0;   // write-once: no more COP resets
        printf("PASS cop\r\n");
        printf("DONE\r\n");
        while(true) {
        }
    }
    Timer t;
    t.start();
    while(t.read_ms() < 1500) {
        SIM->SRVCOP = 0x55;
        SIM->SRVCOP = 0xAA;
        wait_us(100000);
    }
    printf("serviced for %d ms, stopping\r\n", t.read_ms());
    while(true) {
    }
}
