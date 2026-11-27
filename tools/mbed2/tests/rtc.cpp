// RTC registers the way the KLXX rtc_api.c drives them (the KL05Z target leaves DEVICE_RTC out, so mbed's
// time() is not available): RTC clock gate, OSC32KSEL, TSR write with TCE off, TCE on; 2.2 s later TSR moved by
// 2, and the alarm flag is set when TSR passes TAR.
#include "mbed.h"

int main()
{
    SIM->SCGC6 |= SIM_SCGC6_RTC_MASK;
    SIM->SOPT1 = (SIM->SOPT1 & ~SIM_SOPT1_OSC32KSEL_MASK) | SIM_SOPT1_OSC32KSEL(0);
    RTC->CR |= RTC_CR_OSCE_MASK;
    RTC->SR &= ~RTC_SR_TCE_MASK;
    RTC->TSR = 1000000;
    RTC->TAR = 1000000;
    printf("TIF %d\r\n", (int)((RTC->SR & RTC_SR_TIF_MASK) != 0));
    RTC->SR |= RTC_SR_TCE_MASK;
    Timer t;
    t.start();
    while(t.read_ms() < 2200) {
    }
    unsigned now = RTC->TSR;
    printf("TSR %u SR 0x%x\r\n", now, (unsigned)RTC->SR);
    printf("%s rtc\r\n", now == 1000002 ? "PASS" : "FAIL");
    printf("%s alarm\r\n", (RTC->SR & RTC_SR_TAF_MASK) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
