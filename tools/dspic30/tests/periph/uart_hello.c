/* UART1 echo + Timer1 tick + LATD toggle: exercises intc, timer1, uart1, portd. */
#include <xc.h>
_FOSC(CSW_FSCM_OFF & XT_PLL8);
_FWDT(WDT_OFF);
_FBORPOR(PBOR_OFF & PWRT_OFF & MCLR_EN);      /* blank silicon would be PWRT_64 */
volatile unsigned int ticks, echoed;
void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) { ticks++; LATDbits.LATD0 ^= 1; IFS0bits.T1IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _U1RXInterrupt(void)
{
    while(U1STAbits.URXDA) { char c = U1RXREG; U1TXREG = (c >= 'a' && c <= 'z') ? c - 32 : c; echoed++; }
    IFS0bits.U1RXIF = 0;
}
static void puts1(const char *s) { while(*s) { while(U1STAbits.UTXBF); U1TXREG = *s++; } }
int main(void)
{
    TRISDbits.TRISD0 = 0;
    U1BRG = 15; U1MODE = 0x8000; U1STA = 0x0400;
    IFS0bits.U1RXIF = 0; IEC0bits.U1RXIE = 1;
    PR1 = 29999; TMR1 = 0; T1CON = 0x8000; IFS0bits.T1IF = 0; IEC0bits.T1IE = 1;   /* 1 kHz at 30 MIPS */
    puts1("hello from dsPIC30F5011\r\n");
    for(;;) { }
}
