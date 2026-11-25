/* dsPIC33FJ128MC802 smoke test: FRC+PLL to ~39.6 MIPS, Timer1 interrupt at 1 kHz, UART1 output
 * (pins not mapped: the model sends regardless), LATB toggling. Results in r[] at 0x1000. */
#include <xc.h>
#pragma config FNOSC = FRC, IESO = OFF
#pragma config POSCMD = NONE, OSCIOFNC = ON, FCKSM = CSECMD
#pragma config FWDTEN = OFF
#pragma config FPWRT = PWR1

volatile unsigned int r[16] __attribute__((address(0x1000)));
volatile unsigned int ticks;

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) { ticks++; LATBbits.LATB0 ^= 1; IFS0bits.T1IF = 0; }

static void puts1(const char *s) { while(*s) { while(U1STAbits.UTXBF); U1TXREG = *s++; } }

int main(void)
{
    /* PLL: Fin 7.37 MHz / N1 2 * M 43 / N2 2 = 79.2 MHz Fosc, Fcy 39.6 MHz */
    CLKDIVbits.PLLPRE = 0; PLLFBD = 41; CLKDIVbits.PLLPOST = 0;
    __builtin_write_OSCCONH(0x01);          /* NOSC = FRC + PLL */
    __builtin_write_OSCCONL(OSCCON | 0x01);
    while(OSCCONbits.COSC != 0x1);
    while(!OSCCONbits.LOCK);
    r[1] = OSCCON;
    TRISBbits.TRISB0 = 0;
    U1BRG = 21; U1MODE = 0x8000; U1STA = 0x0400;     /* 39.6e6 / (16 * 22) = 112.5 kbaud */
    PR1 = 39612; TMR1 = 0; T1CON = 0x8000; IFS0bits.T1IF = 0; IEC0bits.T1IE = 1;
    puts1("dsPIC33FJ128MC802 up\r\n");
    while(ticks < 10);
    r[2] = ticks;
    r[0] = 0xD0E;
    for(;;);
}
