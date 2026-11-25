/* dsPIC33FJ128MC802 peripherals: ADC1 through DMA, ECAN loopback, MCPWM, QEI, pin select (OC1 on RP0,
 * INT1 from RP2), CRC-8, comparator, RTCC, PMP. Results in r[] at 0x1000; r[0] = last step.
 * The script sets AN2 = 1.0 V, AN3 = 2.0 V, AN4 = 0.5 V, AN5 = 2.5 V, drives RB2 high at 40 ms and
 * moves qei1 by +100 counts at 30 ms. */
#include <xc.h>
#pragma config FNOSC = FRC, IESO = OFF
#pragma config POSCMD = NONE, OSCIOFNC = ON, FCKSM = CSECMD
#pragma config FWDTEN = OFF
#pragma config FPWRT = PWR1

volatile unsigned int r[40] __attribute__((address(0x1000)));
unsigned int adcBuf[8] __attribute__((space(dma), aligned(16)));
unsigned int canBuf[4][8] __attribute__((space(dma), aligned(64)));
volatile unsigned int int1hits;

void __attribute__((interrupt, no_auto_psv)) _INT1Interrupt(void) { int1hits++; IFS1bits.INT1IF = 0; }

int main(void)
{
    unsigned int i;
    CLKDIVbits.PLLPRE = 0; PLLFBD = 41; CLKDIVbits.PLLPOST = 0;
    __builtin_write_OSCCONH(0x01); __builtin_write_OSCCONL(OSCCON | 0x01);
    while(OSCCONbits.COSC != 0x1);

    /* 1: ADC1 12-bit, AN2..AN5 scanned, results to DMA0 in conversion order */
    AD1PCFGL = 0xFFC3; AD1CSSL = 0x003C;
    AD1CON1 = 0x04E4;            /* AD12B, SSRC auto, ASAM; ADDMABM = 0 set below */
    AD1CON1bits.ADDMABM = 1;
    AD1CON2 = 0x040C;            /* CSCNA, SMPI = 3 (4 per interrupt) */
    AD1CON3 = 0x0F05;
    AD1CON4 = 0;
    DMA0CON = 0x0000;            /* word, peripheral to RAM, post-increment, continuous */
    DMA0PAD = (unsigned int)&ADC1BUF0; DMA0CNT = 3;
    DMA0REQ = 13;
    DMA0STA = __builtin_dmaoffset(adcBuf);
    DMA0CONbits.CHEN = 1;
    AD1CON1bits.ADON = 1;
    while(!IFS0bits.DMA0IF);
    AD1CON1bits.ADON = 0;
    r[1] = adcBuf[0]; r[2] = adcBuf[1]; r[3] = adcBuf[2]; r[4] = adcBuf[3];
    r[0] = 1;

    /* 2: ECAN loopback: TX buffer 0 -> filter 0 -> RX buffer 1, buffers in DMA RAM */
    C1CTRL1bits.REQOP = 4; while(C1CTRL1bits.OPMODE != 4);
    C1CFG1 = 0x0003; C1CFG2 = 0x01BA;
    C1FCTRL = 0x0000;            /* 4 buffers */
    C1CTRL1bits.WIN = 1;
    C1RXM0SID = 0xFFEB; C1RXM0EID = 0xFFFF;
    C1RXF0SID = 0x123 << 5; C1BUFPNT1bits.F0BP = 1; C1FMSKSEL1bits.F0MSK = 0; C1FEN1 = 0x0001;
    C1CTRL1bits.WIN = 0;
    DMA1CON = 0x2020; DMA1PAD = (unsigned int)&C1TXD; DMA1CNT = 7; DMA1REQ = 70;
    DMA1STA = __builtin_dmaoffset(canBuf); DMA1CONbits.CHEN = 1;
    DMA2CON = 0x0020; DMA2PAD = (unsigned int)&C1RXD; DMA2CNT = 7; DMA2REQ = 34;
    DMA2STA = __builtin_dmaoffset(canBuf); DMA2CONbits.CHEN = 1;
    C1TR01CONbits.TXEN0 = 1; C1TR01CONbits.TXEN1 = 0;
    canBuf[0][0] = 0x123 << 2; canBuf[0][1] = 0; canBuf[0][2] = 2; canBuf[0][3] = 0xBEEF;
    C1CTRL1bits.REQOP = 2; while(C1CTRL1bits.OPMODE != 2);
    C1TR01CONbits.TXREQ0 = 1;
    while(C1TR01CONbits.TXREQ0);
    for(i = 0; i < 1000 && !C1RXFUL1bits.RXFUL1; i++);
    r[5] = canBuf[1][0]; r[6] = canBuf[1][2]; r[7] = canBuf[1][3]; r[8] = C1RXFUL1; r[9] = C1VECbits.ICODE;
    r[0] = 2;

    /* 3: MCPWM1 20 kHz free-running, pair 1 at 25 % */
    P1TPER = 1979; PWM1CON1 = 0x0011; P1DC1 = 990; P1TCON = 0x8000;
    r[10] = P1TPER;
    r[0] = 3;

    /* 4: QEI1 x4, reset on MAXCNT; the script moves it +100 */
    MAX1CNT = 999; POS1CNT = 0; QEI1CON = 0x0700;
    r[0] = 4;

    /* 5: pin select: OC1 on RP0 (RB0), INT1 from RP2 (RB2) */
    __builtin_write_OSCCONL(OSCCON & ~0x40);
    RPOR0bits.RP0R = 18; RPINR0bits.INT1R = 2;
    __builtin_write_OSCCONL(OSCCON | 0x40);
    TRISBbits.TRISB2 = 1; AD1PCFGL = 0xFFFF;
    OC1CON = 0; OC1R = 10; OC1CON = 0x0002;     /* single compare: pin high -> low at match; starts high */
    r[11] = PORTBbits.RB0;
    TMR2 = 0; PR2 = 0xFFFF; T2CON = 0x8000;      /* the compare needs a running time base */
    IFS1bits.INT1IF = 0; IEC1bits.INT1IE = 1;
    r[0] = 5;

    /* 6: CRC-8 (poly 0x07), augmented: "123456789" then one zero byte -> 0xF4 */
    CRCCON = 0x0007; CRCXOR = 0x0007; CRCWDAT = 0;
    { const char *s = "123456789"; while(*s) CRCDAT = *s++; CRCDAT = 0; }
    CRCCONbits.CRCGO = 1;
    while(!CRCCONbits.CRCMPT);
    r[12] = CRCWDAT & 0xFF;
    r[0] = 6;

    /* 7: comparators: C1: C1IN+ (AN5 2.5 V) vs C1IN- (AN4 0.5 V) -> 1; C2: CVREF (8/24 * 3.3 = 1.1 V) vs C2IN- (AN2 1.0 V) -> 1 */
    CVRCON = 0x00A8;             /* CVREN, CVRR, CVR = 8 */
    CMCON = 0x0C01;              /* C1EN, C2EN, C1POS = C1IN+, C2POS = CVREF */
    for(i = 0; i < 2000; i++);
    r[13] = CMCON;
    r[0] = 7;

    /* 8: RTCC: write 12:34:56, enable */
    __builtin_write_RTCWEN();
    RCFGCALbits.RTCPTR = 0; RTCVAL = 0x3456;
    RCFGCALbits.RTCPTR = 1; RTCVAL = 0x0312;
    RCFGCALbits.RTCEN = 1;
    r[0] = 8;

    /* 9: PMP master write: BUSY right after starting */
    PMCON = 0x8300; PMMODE = 0x0204; PMAEN = 0x0001; PMADDR = 0x0001;
    PMDIN1 = 0x5A;
    r[14] = PMMODEbits.BUSY;
    while(PMMODEbits.BUSY);
    r[15] = PMADDR;
    r[0] = 9;

    while(int1hits == 0);
    r[16] = int1hits;
    r[17] = POS1CNT;
    r[18] = PORTBbits.RB0;           /* OC1 drove RP0 low at the compare */
    RCFGCALbits.RTCPTR = 0;
    while(RTCVAL == 0x3456);         /* the seconds advance once per second */
    RCFGCALbits.RTCPTR = 0; r[19] = RTCVAL;
    r[0] = 10;
    for(;;);
}
