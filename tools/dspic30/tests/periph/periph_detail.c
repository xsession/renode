/* Detailed behaviour: UART buffer/timing, lazy timer flag, Sleep/Idle, PMD, SPI/I2C timing, DCI loopback,
 * pin routing (INT1 + IC1 on RD8, CN on RB0), analog pins, clock switch. Results in r[] at 0x0A00;
 * r[0] = step reached. The script drives RF6 (INT0) high at 30 ms, RD8 at 60 ms, RB0 at 70 ms. */
#include <xc.h>
_FOSC(CSW_ON_FSCM_OFF & XT_PLL8);
_FWDT(WDT_OFF);
_FBORPOR(PBOR_OFF & PWRT_OFF & MCLR_EN);      /* blank silicon would be PWRT_64 */

volatile unsigned int r[40] __attribute__((address(0x0A00)));
volatile unsigned int t1ticks, int0hits, int1hits, cnhits, dcihits;

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) { t1ticks++; IFS0bits.T1IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _INT0Interrupt(void) { int0hits++; IFS0bits.INT0IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _INT1Interrupt(void) { int1hits++; IFS1bits.INT1IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _CNInterrupt(void) { cnhits++; IFS0bits.CNIF = 0; }
void __attribute__((interrupt, no_auto_psv)) _DCIInterrupt(void) { dcihits++; IFS2bits.DCIIF = 0; }

int main(void)
{
    unsigned int i, a, b;
    /* 1: UART1 at 9600 baud: 5 quick writes -> buffer full, TRMT clear; time until TRMT via Timer2 */
    U1BRG = 95; U1MODE = 0x8000; U1STA = 0x0400;       /* 14.7456 MHz / (16 * 96) = 9600 */
    T2CON = 0; TMR2 = 0; PR2 = 0xFFFF; T2CON = 0x8030; /* 1:256 */
    for(i = 0; i < 5; i++) U1TXREG = 'A' + i;
    r[1] = U1STA;
    while(!U1STAbits.TRMT);
    r[2] = TMR2;                                        /* 5 chars * 10 bits / 9600 = 5.2 ms = 300 ticks */
    T2CON = 0;
    r[0] = 1;

    /* 2: lazy flag: Timer3 at 147 kHz, interrupt disabled, count flag polls for ~1 ms */
    PR3 = 99; TMR3 = 0; IFS0bits.T3IF = 0; T3CON = 0x8000;
    a = 0;
    for(i = 0; i < 2000; i++) { if(IFS0bits.T3IF) { a++; IFS0bits.T3IF = 0; } }
    r[3] = a;
    T3CON = 0;
    r[0] = 2;

    /* 3: Sleep: Timer1 (internal clock) frozen, woken by INT0 (RF6) driven by the script at 30 ms */
    PR1 = 0xFFFF; TMR1 = 0; T1CON = 0x8000;
    IFS0bits.INT0IF = 0; IEC0bits.INT0IE = 1; IPC0bits.INT0IP = 3;
    __builtin_pwrsav(0);
    r[4] = TMR1;       /* small: frozen during Sleep */
    r[5] = RCON;       /* SLEEP set */
    r[6] = int0hits;
    T1CON = 0;
    RCONbits.SLEEP = 0;
    r[0] = 3;

    /* 4: Idle, woken by the Timer1 interrupt */
    PR1 = 14745; TMR1 = 0; IFS0bits.T1IF = 0; IEC0bits.T1IE = 1; T1CON = 0x8000;
    __builtin_pwrsav(1);
    r[7] = t1ticks; r[8] = RCON;
    IEC0bits.T1IE = 0; T1CON = 0;
    r[0] = 4;

    /* 5: PMD: Timer1 disabled reads 0 */
    PR1 = 1234; PMD1bits.T1MD = 1; r[9] = PR1; PMD1bits.T1MD = 0; r[10] = PR1;
    r[0] = 5;

    /* 6: SPI1 at Fcy/64: SPIRBF not set right after the write, set after the transfer */
    SPI1CON = 0x0020; SPI1STAT = 0x8000;
    SPI1BUF = 0xA5; r[11] = SPI1STAT; while(!SPI1STATbits.SPIRBF); r[12] = SPI1STAT; r[13] = SPI1BUF;
    SPI1STAT = 0;
    /* 7: I2C start stays busy for a bit time */
    I2CBRG = 140; I2CCON = 0x8000; I2CCONbits.SEN = 1; r[14] = I2CCON; while(I2CCONbits.SEN); r[15] = I2CSTAT;
    I2CCONbits.PEN = 1; while(I2CCONbits.PEN); I2CCON = 0;
    r[0] = 7;

    /* 8: DCI master loopback: 16-bit words, 2 slots, 1 word per interrupt */
    DCICON1 = 0x0880;                                  /* DLOOP, UNFM (repeat last word), master */
    DCICON2 = (0 << 10) | (1 << 5) | 15;               /* BLEN 1 word, 2 slots, 16-bit */
    DCICON3 = 9;
    TSCON = 1; RSCON = 1;
    TXBUF0 = 0x1234;
    IFS2bits.DCIIF = 0; IEC2bits.DCIIE = 1;
    DCICON1bits.DCIEN = 1;
    while(dcihits < 3);
    r[16] = RXBUF0; r[17] = DCISTAT; DCICON1 = 0; IEC2bits.DCIIE = 0;
    r[0] = 8;

    /* 9: RD8 drives INT1 and IC1 (script raises RD8 at 60 ms); RB0 change -> CN2 (at 70 ms) */
    TRISD = 0xFFFF; TRISB = 0xFFFF; ADPCFG = 0xFFFF;
    IC1CON = 0x0083; PR2 = 0xFFFF; TMR2 = 0; T2CON = 0x8000;
    IFS1bits.INT1IF = 0; IEC1bits.INT1IE = 1;
    CNEN1 = 1 << 2; IFS0bits.CNIF = 0; IEC0bits.CNIE = 1;
    while(int1hits == 0 || cnhits == 0);
    r[18] = int1hits; r[19] = IC1CONbits.ICBNE; r[20] = cnhits; r[21] = PORTB & 1;
    /* analog pins read 0 */
    ADPCFG = 0xFFFE; r[22] = PORTB & 1; ADPCFG = 0xFFFF;
    r[0] = 9;

    /* 10: clock switch to FRC (7.37 MHz -> Fcy 1.8425 MHz) */
    __builtin_write_OSCCONH(0x01);
    __builtin_write_OSCCONL(0x01);
    while(OSCCONbits.COSC != 1);
    r[23] = OSCCON;
    r[0] = 10;
    for(;;);
}
