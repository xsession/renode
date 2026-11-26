/* dsPIC33EP128GM604 motor-control peripherals: PLL to 59.88 MIPS; high-speed PWM1 (20 kHz complementary,
 * dead time, IOCON/FCLCON written through the PWMKEY unlock, TRIG1 starting ADC1 conversions, override,
 * FLT1 from RC4 through RPINR12, cycle-by-cycle); QEI1 (QEA1/QEB1 from RC3/RC5 through RPINR14, plus
 * `qei1 Move`), with the >= compare interrupt; op amp 1 (follower, C1IN1+ = AN4 -> OA1OUT = AN3) feeding
 * comparator 4 (C4IN1+ AN6 against C4IN2- = AN3); the CTMU charging AN5 for 10 us; a PTG sequence
 * (timer wait, PTGO12 ADC trigger, counter loop, interrupts); UART1 TX on RP37 (RB5).
 * Results in r[] at 0x1000; r[0] = last step. The script sets AN4 = 1.0 V and AN6 = 2.0 V, moves the
 * encoder and drives RC4 (fault) once the firmware has reached its final loop. */
#include <xc.h>
#include <stdint.h>
#include <libpic30.h>
#pragma config FNOSC = FRC, IESO = OFF, PWMLOCK = ON
#pragma config POSCMD = NONE, OSCIOFNC = ON, FCKSM = CSECMD
#pragma config FWDTEN = OFF
#pragma config JTAGEN = OFF

volatile uint16_t r[16] __attribute__((address(0x1000)));
volatile uint16_t adHits, pwmHits, qeiHits, ptg0Hits, ptg1Hits;

void __attribute__((interrupt, no_auto_psv)) _AD1Interrupt(void) { adHits++; IFS0bits.AD1IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _PWM1Interrupt(void)
{
    pwmHits++;
    __builtin_write_PWMSFR(&FCLCON1, FCLCON1, &PWMKEY);     /* acknowledge (FLTSTAT stays while active) */
    IFS5bits.PWM1IF = 0;
}
void __attribute__((interrupt, no_auto_psv)) _QEI1Interrupt(void)
{
    qeiHits++;
    QEI1STATbits.PCHEQIRQ = 0;
    IFS3bits.QEI1IF = 0;
}
void __attribute__((interrupt, no_auto_psv)) _PTG0Interrupt(void) { ptg0Hits++; IFS9bits.PTG0IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _PTG1Interrupt(void) { ptg1Hits++; IFS9bits.PTG1IF = 0; }

static uint16_t convert(uint16_t an)
{
    AD1CON1 = 0x0400;                   /* 12-bit, manual */
    AD1CON2 = 0; AD1CON3 = 0x0007; AD1CON4 = 0;
    AD1CHS0 = an;
    AD1CON1bits.ADON = 1;
    AD1CON1bits.SAMP = 1;
    __delay32(200);
    AD1CON1bits.SAMP = 0;
    while(!AD1CON1bits.DONE);
    AD1CON1bits.ADON = 0;
    return ADC1BUF0;
}

int main(void)
{
    uint16_t a;

    /* 1: FRC x 65 / 2 / 2 = 119.76 MHz, Fcy 59.88 MHz */
    CLKDIVbits.PLLPRE = 0; PLLFBD = 63; CLKDIVbits.PLLPOST = 0;
    __builtin_write_OSCCONH(0x01); __builtin_write_OSCCONL(OSCCON | 0x01);
    while(OSCCONbits.COSC != 0x1);
    ANSELA = 0; ANSELB = 0x000E; ANSELC = 0x0001;     /* AN3-AN5 (RB1-RB3), AN6 (RC0) */
    r[1] = OSCCONbits.COSC;                         /* 1 */
    r[0] = 1;

    /* 2: PWM1: 20 kHz (5988 ticks of 8.35 ns), 25 % duty, complementary with 60-tick dead times. IOCON1 and
     * FCLCON1 are locked (PWMLOCK = ON): a plain write is ignored, the PWMKEY sequence lets it through. */
    PTCON2 = 0;
    PTPER = 5987;
    PDC1 = 1497;
    DTR1 = 60; ALTDTR1 = 60;
    PWMCON1 = 0x0000;                               /* primary time base, PDC1, edge-aligned */
    IOCON1 = 0x0000;                                /* ignored: locked */
    r[2] = IOCON1;                                  /* 0xC000 (reset value) */
    __builtin_write_PWMSFR(&FCLCON1, 0x0003, &PWMKEY);       /* faults off */
    __builtin_write_PWMSFR(&IOCON1, 0xC000, &PWMKEY);        /* PENH, PENL, complementary */
    TRIG1 = 100;
    TRGCON1 = 0x0000;
    PTCONbits.PTEN = 1;
    r[0] = 2;

    /* 3: TRIG1 starts ADC1 conversions (SSRCG = 1, SSRC = 000: PWM generator 1), 10 of them */
    AD1CON1 = 0x0414;                               /* 12-bit, SSRCG, SSRC = 000, ASAM */
    AD1CON2 = 0; AD1CON3 = 0x0007; AD1CON4 = 0; AD1CHS0 = 4;
    IFS0bits.AD1IF = 0; IEC0bits.AD1IE = 1;
    AD1CON1bits.ADON = 1;
    while(adHits < 10);
    AD1CON1bits.ADON = 0;
    IEC0bits.AD1IE = 0;
    r[3] = ADC1BUF0;                                /* AN4 = 1.0 V: 0x04D9 */
    r[0] = 3;

    /* 4: override PWM1H high, PWM1L low */
    __builtin_write_PWMSFR(&IOCON1, 0xC380 , &PWMKEY);       /* OVRENH, OVRENL, OVRDAT = 10 */
    __delay32(100);
    r[4] = PORTB & 0xC000;                          /* 0x4000 (RB14 high, RB15 low) */
    __builtin_write_PWMSFR(&IOCON1, 0xC000, &PWMKEY);
    r[0] = 4;

    /* 5: op amp 1 as a follower: OA1OUT (AN3) = C1IN1+ (AN4); comparator 4: C4IN1+ (AN6) vs C4IN2- (AN3) */
    CM1CON = 0x8400;                                /* CON, OPMODE */
    r[5] = convert(3);                              /* 1.0 V: 0x04D9 */
    CM4CON = 0x8001;                                /* CON, CCH = 01 (C4IN2-) */
    r[6] = CMSTAT & 0x0008;                         /* C4OUT: 2.0 V > 1.0 V: 0x0008 */
    r[0] = 5;

    /* 6: CTMU: 0.55 uA into AN5 for 10 us (Timer1, 599 + 1 cycles): 1.1 V on 5 pF -> about 0x0555 */
    AD1CHS0 = 5;
    CTMUICON = 0x0100;                              /* IRNG = 01: 0.55 uA */
    CTMUCON1 = 0x8200;                              /* CTMUEN, IDISSEN: discharge */
    CTMUCON1bits.IDISSEN = 0;
    PR1 = 599; TMR1 = 0; IFS0bits.T1IF = 0;
    T1CON = 0x8000;
    CTMUCON2bits.EDG1STAT = 1;                      /* current on */
    while(!IFS0bits.T1IF);
    CTMUCON2bits.EDG1STAT = 0;                      /* current off */
    T1CON = 0;
    a = convert(5);
    r[7] = a >= 0x0500 && a <= 0x05B0;              /* 1 */
    r[8] = a;
    CTMUCON1 = 0;
    r[0] = 6;

    /* 7: PTG: wait PTGT0LIM + 1 clocks, PTGIRQ 0, PTGTRIG 12 (ADC), loop three times; then PTGIRQ 1 */
    PTGCON = 0x0000;                                /* Fp */
    PTGT0LIM = 1000;                                /* longer than an ADC conversion */
    PTGC0LIM = 2;
    PTGQUE0 = 0x7008;                               /* STEP0 PTGCTRL wait T0, STEP1 PTGIRQ 0 */
    PTGQUE1 = 0xC08C;                               /* STEP2 PTGTRIG 12, STEP3 PTGJMPC0 0 */
    PTGQUE2 = 0x0B71;                               /* STEP4 PTGIRQ 1, STEP5 wait for PTGSWT */
    AD1CON1 = 0x0474;                               /* 12-bit, SSRCG, SSRC = 011 (PTGO12), ASAM */
    AD1CON2 = 0; AD1CON3 = 0x0007; AD1CHS0 = 4;
    adHits = 0;
    IFS0bits.AD1IF = 0; IEC0bits.AD1IE = 1;
    AD1CON1bits.ADON = 1;
    IFS9bits.PTG0IF = 0; IEC9bits.PTG0IE = 1;
    IFS9bits.PTG1IF = 0; IEC9bits.PTG1IE = 1;
    PTGCSTbits.PTGEN = 1;
    PTGCSTbits.PTGSTRT = 1;
    while(!ptg1Hits || adHits < 3);                 /* the last conversion ends after PTGIRQ 1 */
    AD1CON1bits.ADON = 0;
    r[9] = ptg0Hits << 8 | adHits;                  /* 0x0303 */
    r[0] = 7;

    /* 8: UART1 TX on RP37 (RB5) */
    RPOR1bits.RP37R = 1;
    U1BRG = 32;
    U1MODE = 0x8000; U1STA = 0x0400;
    U1TXREG = '6'; U1TXREG = '0'; U1TXREG = '4';
    while(!U1STAbits.TRMT);
    r[0] = 8;

    /* 9: QEI1 from RC3/RC5, compare >= 500; FLT1 from RC4, cycle by cycle, with its interrupt */
    RPINR14bits.QEA1R = 51;                         /* RPI51 = RC3 */
    RPINR14bits.QEB1R = 53;                         /* RPI53 = RC5 */
    QEI1GECL = 500; QEI1GECH = 0;
    QEI1STATbits.PCHEQIEN = 1;
    IFS3bits.QEI1IF = 0; IEC3bits.QEI1IE = 1;
    QEI1CON = 0x8000;                               /* QEIEN, x4 */
    RPINR12bits.FLT1R = 52;                         /* RPI52 = RC4 */
    pwmHits = 0;
    __builtin_write_PWMSFR(&FCLCON1, 0x0001, &PWMKEY);      /* FLT1, active-high, cycle by cycle */
    PWMCON1bits.FLTIEN = 1;
    IFS5bits.PWM1IF = 0; IEC5bits.PWM1IE = 1;
    r[0] = 9;
    for(;;) {
        r[10] = POS1CNTL;
        r[11] = qeiHits;
        r[12] = pwmHits != 0;
        r[13] = PORTB & 0xC000;
    }
}
