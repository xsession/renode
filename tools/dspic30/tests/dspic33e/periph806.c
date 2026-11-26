/* dsPIC33EP512GP806 peripherals: PLL to 60 MIPS, ports with ANSEL, ADC1 scan into ADC1BUF0-2
 * (AN0, AN5, AN24), ADC1 to DMA0 (ADDMAEN), the 32-bit CRC (CRC-32/MPEG-2 of "123456789"),
 * comparator 1 against the CVREF ladder, OC1 edge-aligned PWM looped back into IC1 through the pin
 * select (both clocked by T2CLK), UART1 TX on RP66 (RD2), INT1 from RD4 through RPINR0, change
 * notification on RD5. Results in r[] at 0x1000; r[0] = last step. The script sets AN0 = 1.0 V,
 * AN5 = 2.0 V, AN24 = 0.5 V, the comparator pin C1IN1- (ADC1 channel 16) = 1.0 V, then raises RD4
 * and pulses RD5 once the firmware has reached its final loop. */
#include <xc.h>
#include <stdint.h>
#pragma config FNOSC = FRC, IESO = OFF
#pragma config POSCMD = NONE, OSCIOFNC = ON, FCKSM = CSECMD
#pragma config FWDTEN = OFF
#pragma config JTAGEN = OFF
#pragma config FPWRT = PWR1

volatile uint16_t r[16] __attribute__((address(0x1000)));
volatile uint16_t dmaBuf[4] __attribute__((address(0x1100)));
volatile uint16_t dmaHits, int1Hits, cnHits;

void __attribute__((interrupt, no_auto_psv)) _DMA0Interrupt(void) { dmaHits++; IFS0bits.DMA0IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _INT1Interrupt(void) { int1Hits++; IFS1bits.INT1IF = 0; }
void __attribute__((interrupt, no_auto_psv)) _CNInterrupt(void) { cnHits++; IFS1bits.CNIF = 0; }

int main(void)
{
    static const char text[] = "123456789";
    uint16_t a, b, i;

    /* 1: FRC x 65 / 2 / 2 = 119.76 MHz, Fcy 59.88 MHz */
    CLKDIVbits.PLLPRE = 0; PLLFBD = 63; CLKDIVbits.PLLPOST = 0;
    __builtin_write_OSCCONH(0x01); __builtin_write_OSCCONL(OSCCON | 0x01);
    while(OSCCONbits.COSC != 0x1);
    r[1] = OSCCONbits.COSC;                         /* 1 */
    r[0] = 1;

    /* 2: PORTD: RD1 output high, RD4/RD5 inputs */
    TRISD = 0x0FF1; LATD = 0x0002;
    r[2] = PORTD & 0x0002;                          /* 2 */
    r[0] = 2;

    /* 3: ADC1 12-bit scan of AN0, AN5, AN24 into ADC1BUF0-2, one interrupt per 3 conversions */
    AD1CON1 = 0x04E4;                               /* AD12B, SSRC = 111 auto, ASAM */
    AD1CON2 = 0x0408;                               /* CSCNA, SMPI = 2 */
    AD1CON3 = 0x1F07;                               /* SAMC 31, ADCS 7 */
    AD1CON4 = 0;
    AD1CSSL = 0x0021; AD1CSSH = 0x0100;
    IFS0bits.AD1IF = 0;
    AD1CON1bits.ADON = 1;
    while(!IFS0bits.AD1IF);
    AD1CON1bits.ADON = 0;
    r[3] = ADC1BUF0; r[4] = ADC1BUF1; r[5] = ADC1BUF2;   /* 0x04D9, 0x09B2, 0x026C */
    r[0] = 3;

    /* 4: ADC1 (AN0) to DMA0, one-shot block of four */
    DMA0CON = 0x0001;                               /* word, peripheral to RAM, post-increment, one-shot */
    DMA0REQ = 13;                                   /* ADC1 */
    DMA0PAD = (uint16_t)&ADC1BUF0;
    DMA0STAL = (uint16_t)dmaBuf; DMA0STAH = 0;
    DMA0CNT = 3;
    IFS0bits.DMA0IF = 0; IEC0bits.DMA0IE = 1;
    DMA0CONbits.CHEN = 1;
    AD1CON2 = 0; AD1CHS0 = 0; AD1CON4 = 0x0100;     /* ADDMAEN */
    AD1CON1bits.ADON = 1;
    while(!dmaHits);
    AD1CON1bits.ADON = 0;
    r[6] = dmaBuf[3];                               /* 0x04D9 */
    r[0] = 4;

    /* 5: CRC-32/MPEG-2: polynomial 0x04C11DB7, seed 0xFFFFFFFF, MSb first, 8-bit data */
    CRCCON1 = 0x8000;
    CRCCON2 = 0x071F;
    CRCXORL = 0x1DB7; CRCXORH = 0x04C1;
    CRCWDATL = 0xFFFF; CRCWDATH = 0xFFFF;
    for(i = 0; i < 9; i++)
        *(volatile uint8_t *)&CRCDATL = (uint8_t)text[i];
    IFS4bits.CRCIF = 0;
    CRCCON1bits.CRCGO = 1;
    while(!IFS4bits.CRCIF);
    r[7] = CRCWDATL; r[8] = CRCWDATH;               /* 0xE6E7, 0x0376 */
    r[0] = 5;

    /* 6: comparator 1: VIN+ = CVREF (1/4 + 8/32) x AVDD = 1.65 V, VIN- = C1IN1- (1.0 V) */
    CVRCON = 0x0088;
    CM1CON = 0x8011;                                /* CON, CREF, CCH = 01 */
    r[9] = CMSTAT & 0x0001;                         /* C1OUT = 1 */
    r[0] = 6;

    /* 7: OC1 edge PWM (period OC1RS + 1 = 1000 T2CLK ticks) on RP67 (RD3), captured by IC1 from RD3 */
    T2CON = 0x8030;                                 /* T2CLK = Fcy / 256 */
    RPOR1bits.RP67R = 0x10;                         /* OC1 */
    RPINR7bits.IC1R = 67;
    OC1CON2 = 0x001F;                               /* SYNCSEL: self (period from OC1RS) */
    OC1RS = 999; OC1R = 250;
    OC1CON1 = 0x0006;                               /* OCTSEL = T2CLK, edge-aligned PWM */
    IC1CON2 = 0x0000;                               /* free-running IC1TMR */
    IC1CON1 = 0x0403;                               /* ICTSEL = T2CLK, every rising edge */
    while(!IC1CON1bits.ICBNE);
    a = IC1BUF;
    while(!IC1CON1bits.ICBNE);
    b = IC1BUF;
    r[10] = b - a;                                  /* 1000 */
    IC1CON1 = 0; OC1CON1 = 0; T2CON = 0;
    r[0] = 7;

    /* 8: UART1 TX on RP66 (RD2): 115200 Bd at Fcy 59.88 MHz */
    RPOR1bits.RP66R = 1;                            /* U1TX */
    U1BRG = 32;
    U1MODE = 0x8000; U1STA = 0x0400;
    U1TXREG = '8'; U1TXREG = '0'; U1TXREG = '6';
    while(!U1STAbits.TRMT);
    r[11] = RPOR1;                                  /* 0x1001: RP67 = OC1 (0x10), RP66 = U1TX */
    r[0] = 8;

    /* 9: INT1 from RD4 through RPINR0, change notification on RD5 */
    RPINR0bits.INT1R = 68;
    INTCON2bits.INT1EP = 0;
    IFS1bits.INT1IF = 0; IEC1bits.INT1IE = 1;
    CNENDbits.CNIED5 = 1;
    IFS1bits.CNIF = 0; IEC1bits.CNIE = 1;
    r[0] = 9;
    for(;;) {
        r[12] = int1Hits;                           /* 1 */
        r[13] = cnHits;                             /* 2 */
    }
}
