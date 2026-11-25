/* Exercises ADC, OC PWM, OC toggle -> IC capture, CAN1 -> CAN2, I2C (NACK), SPI, NVM (EEPROM + flash).
 * Results in r[] at 0x0A00, r[0] = 0xD0NE when finished. */
#include <xc.h>
#include <libpic30.h>
_FOSC(CSW_FSCM_OFF & XT_PLL8);
_FWDT(WDT_OFF);
_FBORPOR(PBOR_OFF & PWRT_OFF & MCLR_EN);      /* blank silicon would be PWRT_64 */

volatile unsigned int r[32] __attribute__((address(0x0A00)));
unsigned int ee_word __attribute__((space(eedata), aligned(2))) = 0x1234;
const unsigned int __attribute__((space(prog), aligned(64))) flash_row[32] = { 0 };

static unsigned int tbl_read(unsigned int page, unsigned int offset)
{
    TBLPAG = page;
    return __builtin_tblrdl(offset);
}

static void nvm_go(unsigned int op)
{
    NVMCON = op;
    __builtin_write_NVM();
    while(NVMCONbits.WR);
}

int main(void)
{
    /* ---- ADC: AN3, manual sample, then auto-convert ---- */
    ADPCFG = 0xFFF7; ADCHS = 3; ADCSSL = 0; ADCON3 = 0x0F02; ADCON2 = 0; ADCON1 = 0x8000;
    ADCON1bits.SAMP = 1; __delay32(100); ADCON1bits.SAMP = 0; while(!ADCON1bits.DONE);
    r[1] = ADCBUF0;
    ADCON1 = 0; ADCON1 = 0x80E0 | 0x0200;  /* auto-convert, signed integer */
    ADCON1bits.SAMP = 1; while(!ADCON1bits.DONE);
    r[2] = ADCBUF0;
    ADCON1 = 0;

    /* ---- Timer2 base 300 kHz: OC1 PWM 25 %, OC2 toggle -> IC1 ---- */
    PR2 = 99; TMR2 = 0;
    OC1RS = 25; OC1R = 25; OC1CON = 0x0006;
    OC2R = 10; OC2CON = 0x0003;
    IC1CON = 0x0083;              /* ICTMR = Timer2, every rising edge */
    T2CON = 0x8000;
    while(!IC1CONbits.ICBNE);
    { unsigned int a, b; while(!IC1CONbits.ICBNE); a = IC1BUF; while(!IC1CONbits.ICBNE); b = IC1BUF; r[3] = a; r[4] = b; }
    r[5] = IFS0bits.OC2IF;

    /* ---- CAN1 -> CAN2 (normal mode, accept all) ---- */
    C1CTRLbits.REQOP = 4; C2CTRLbits.REQOP = 4;
    C1RXM0SID = 0; C1RXM0EIDH = 0; C1RXM0EIDL = 0; C2RXM0SID = 0; C2RXM0EIDH = 0; C2RXM0EIDL = 0;
    C1CTRLbits.REQOP = 0; C2CTRLbits.REQOP = 0;
    while(C1CTRLbits.OPMODE != 0 || C2CTRLbits.OPMODE != 0);
    C1TX0SID = (0x123 & 0x3F) << 2 | (0x123 >> 6) << 11;
    C1TX0DLC = 3 << 3;
    C1TX0B1 = 0xBBAA; C1TX0B2 = 0x00CC;
    C1TX0CONbits.TXREQ = 1;
    while(C1TX0CONbits.TXREQ);
    { unsigned int n = 0; while(!C2RX0CONbits.RXFUL && n < 60000) n++; }
    r[6] = C2RX0SID; r[7] = C2RX0DLC; r[8] = C2RX0B1; r[9] = C2RX0B2; r[10] = C2INTF; r[11] = C1INTF;

    /* ---- I2C to address 0x50: no device -> NACK ---- */
    I2CBRG = 100; I2CCON = 0x8000;
    I2CCONbits.SEN = 1; while(I2CCONbits.SEN);
    I2CTRN = 0x50 << 1; while(I2CSTATbits.TRSTAT);
    r[12] = I2CSTATbits.ACKSTAT;
    I2CCONbits.PEN = 1; while(I2CCONbits.PEN);

    /* ---- SPI1 master, no device: reads 0xFF ---- */
    SPI1CON = 0x0120; SPI1STAT = 0x8000;
    SPI1BUF = 0x5A; while(!SPI1STATbits.SPIRBF);
    r[13] = SPI1BUF;

    /* ---- EEPROM: erase + write a word, read back ---- */
    {
        unsigned int page = __builtin_tblpage(&ee_word), off = __builtin_tbloffset(&ee_word);
        r[14] = tbl_read(page, off);
        NVMADRU = page; NVMADR = off; nvm_go(0x4044);
        r[15] = tbl_read(page, off);
        TBLPAG = page; __builtin_tblwtl(off, 0xBEEF);
        NVMADRU = page; NVMADR = off; nvm_go(0x4004);
        r[16] = tbl_read(page, off);
    }
    /* ---- flash: erase the row, program 32 words, read two back ---- */
    {
        unsigned int page = __builtin_tblpage(flash_row), off = __builtin_tbloffset(flash_row), i;
        NVMADRU = page; NVMADR = off; nvm_go(0x4041);
        r[17] = tbl_read(page, off);
        TBLPAG = page;
        for(i = 0; i < 32; i++) { __builtin_tblwtl(off + 2 * i, 0x1000 + i); __builtin_tblwth(off + 2 * i, 0x55); }
        NVMADRU = page; NVMADR = off; nvm_go(0x4001);
        r[18] = tbl_read(page, off); r[19] = tbl_read(page, off + 62);
        TBLPAG = page; r[20] = __builtin_tblrdh(off);
    }
    r[21] = RCON;
    r[0] = 0xD0E;
    for(;;);
}
