/* dsPIC33FJ128MC804 (44-pin) additions: PORTC, AN6 on RC0, UART1 TX through RP20 (RC4), change
 * notification on RC5 (CN26), audio DAC1 (right channel from FVCO through ACLKCON). Results in r[] at
 * 0x1000; r[0] = last step. The script sets AN6 = 1.0 V, drives RC3 high and pulses RC5. */
#include <xc.h>
#pragma config FNOSC = FRC, IESO = OFF
#pragma config POSCMD = NONE, OSCIOFNC = ON, FCKSM = CSECMD
#pragma config FWDTEN = OFF
#pragma config FPWRT = PWR1

volatile unsigned int r[16] __attribute__((address(0x1000)));
volatile unsigned int cnHits, dacHits;

void __attribute__((interrupt, no_auto_psv)) _CNInterrupt(void) { cnHits++; IFS1bits.CNIF = 0; }
void __attribute__((interrupt, no_auto_psv)) _DAC1RInterrupt(void) { dacHits++; IFS4bits.DAC1RIF = 0; }

int main(void)
{
    unsigned int i;
    CLKDIVbits.PLLPRE = 0; PLLFBD = 41; CLKDIVbits.PLLPOST = 0;     /* FRC x 43 / 2 / 2: Fcy 39.6 MHz */
    __builtin_write_OSCCONH(0x01); __builtin_write_OSCCONL(OSCCON | 0x01);
    while(OSCCONbits.COSC != 0x1);

    /* 1: PORTC outputs RC6/RC7, input RC3 (driven by the script) */
    AD1PCFGL = 0xFFFF;
    TRISC = 0x003F; LATC = 0x0080;
    r[1] = PORTC & 0x00C8;

    /* 2: AN6 (RC0), 12-bit manual conversion */
    AD1PCFGLbits.PCFG6 = 0;
    AD1CON1 = 0x0400; AD1CON2 = 0; AD1CON3 = 0x0005; AD1CHS0 = 6;
    AD1CON1bits.ADON = 1;
    AD1CON1bits.SAMP = 1;
    for(i = 0; i < 100; i++);
    AD1CON1bits.SAMP = 0;
    while(!AD1CON1bits.DONE);
    r[2] = ADC1BUF0;
    AD1PCFGL = 0xFFFF;

    /* 3: UART1 TX on RP20 (RC4) */
    __builtin_write_OSCCONL(OSCCON & ~0x40);
    RPOR10bits.RP20R = 3;           /* U1TX */
    __builtin_write_OSCCONL(OSCCON | 0x40);
    U1BRG = 21;                     /* 115200 at 39.6 MHz, BRGH = 0 */
    U1MODE = 0x8000; U1STA = 0x0400;
    U1TXREG = '8'; U1TXREG = '0'; U1TXREG = '4';
    while(!U1STAbits.TRMT);
    r[3] = RPOR10;

    /* 4: change notification on RC5 (CN26) */
    CNEN2bits.CN26IE = 1;
    IFS1bits.CNIF = 0; IEC1bits.CNIE = 1;

    /* 5: audio DAC, right channel: ACLK = FVCO / 1, DACCLK = ACLK / 7, empty interrupt */
    ACLKCON = 0x0700;               /* SELACLK = 0 (FVCO), APSTSCLR = 111 (/1) */
    DAC1STAT = 0x0080;              /* ROEN, RITYPE = 0 (empty) */
    DAC1DFLT = 0x8000;
    DAC1CON = 0x0006;               /* DACFDIV = 6 */
    DAC1RDAT = 0x1111; DAC1RDAT = 0x2222; DAC1RDAT = 0x3333; DAC1RDAT = 0x4444;
    r[4] = DAC1STAT;                /* RFULL */
    IFS4bits.DAC1RIF = 0; IEC4bits.DAC1RIE = 1;
    DAC1CONbits.DACEN = 1;
    for(i = 0; i < 4000; i++);
    r[5] = DAC1STAT;                /* REMPTY */
    r[6] = dacHits;
    r[0] = 5;
    for(;;) {
        r[7] = cnHits;
    }
}
