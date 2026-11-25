#include <xc.h>
_FOSC(CSW_FSCM_OFF & XT_PLL8);
_FWDT(WDT_OFF);
_FBORPOR(PBOR_OFF & PWRT_OFF & MCLR_EN);      /* blank silicon would be PWRT_64 */
volatile unsigned int loops, ticks;
void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) { ticks++; IFS0bits.T1IF = 0; }
int main(void) {
    PR1 = 1000; TMR1 = 0; T1CON = 0x8000; IFS0bits.T1IF = 0; IEC0bits.T1IE = 1;
    while (1) { loops++; }
}
