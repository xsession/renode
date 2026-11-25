/* Serial test: SCI-A text out (polled) and RX interrupt (characters from the script),
 * SCI-B FIFO loopback, SPI-A loopback (8 and 16 bit, FIFO), I2C-A write/read of an FRAM at 0x50. */
#include "common.h"

static volatile Uint16 rx_count, rx_last;

static interrupt void scia_rx_isr(void)
{
    rx_last = SciaRegs.SCIRXBUF.all & 0xFF;
    rx_count++;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP9;
}

static void sci_puts(const char *s)
{
    while(*s) {
        while(!SciaRegs.SCICTL2.bit.TXRDY) {
        }
        SciaRegs.SCITXBUF = *s++;
    }
    while(!SciaRegs.SCICTL2.bit.TXEMPTY) {
    }
}

static Uint32 sci_loopback(void)
{
    Uint16 i, got[4], sum = 0;
    ScibRegs.SCICCR.all = 0x0017;                 /* 8N1, loopback */
    ScibRegs.SCICTL1.all = 0x0003;
    ScibRegs.SCIHBAUD = 0;
    ScibRegs.SCILBAUD = 23;
    ScibRegs.SCIFFTX.all = 0xE040;               /* FIFO on */
    ScibRegs.SCIFFRX.all = 0x2044;
    ScibRegs.SCIFFCT.all = 0;
    ScibRegs.SCICTL1.all = 0x0023;               /* out of reset */
    for(i = 0; i < 4; i++) {
        ScibRegs.SCITXBUF = 0x30 + i * 7;
    }
    while(ScibRegs.SCIFFRX.bit.RXFFST < 4) {
    }
    for(i = 0; i < 4; i++) {
        got[i] = ScibRegs.SCIRXBUF.all & 0xFF;
        sum = sum * 3 + got[i];
    }
    return ((Uint32)got[3] << 16) | sum;
}

static Uint32 spi_loopback(void)
{
    Uint16 r8, r16;
    SpiaRegs.SPICCR.all = 0x0017;                 /* reset, loopback, 8 bit */
    SpiaRegs.SPICTL.all = 0x0006;                 /* master, talk */
    SpiaRegs.SPIBRR = 7;
    SpiaRegs.SPICCR.all = 0x0097;                 /* out of reset */
    SpiaRegs.SPITXBUF = 0xA500;                   /* left-justified */
    while(!SpiaRegs.SPISTS.bit.INT_FLAG) {
    }
    r8 = SpiaRegs.SPIRXBUF;
    /* 16-bit with FIFO */
    SpiaRegs.SPICCR.all = 0x001F;
    SpiaRegs.SPIFFTX.all = 0xE040;
    SpiaRegs.SPIFFRX.all = 0x2044;
    SpiaRegs.SPICCR.all = 0x009F;
    SpiaRegs.SPITXBUF = 0x1234;
    SpiaRegs.SPITXBUF = 0xBEEF;
    while(SpiaRegs.SPIFFRX.bit.RXFFST < 2) {
    }
    r16 = SpiaRegs.SPIRXBUF;
    r16 ^= SpiaRegs.SPIRXBUF;
    return ((Uint32)r8 << 16) | r16;
}

static Uint32 i2c_fram(void)
{
    Uint16 i, d[4];
    I2caRegs.I2CMDR.all = 0;
    I2caRegs.I2CPSC.all = 8;                      /* 90 MHz / 9 = 10 MHz module clock */
    I2caRegs.I2CCLKL = 10;
    I2caRegs.I2CCLKH = 5;
    I2caRegs.I2CFFTX.all = 0x6000;                /* FIFO on */
    I2caRegs.I2CFFRX.all = 0x2040;
    I2caRegs.I2CMDR.all = 0x0020;                 /* out of reset */
    /* write: address 0x0123, data 11 22 33 44 */
    I2caRegs.I2CSAR = 0x50;
    I2caRegs.I2CCNT = 6;
    I2caRegs.I2CDXR = 0x01;
    I2caRegs.I2CDXR = 0x23;
    I2caRegs.I2CDXR = 0x11;
    I2caRegs.I2CDXR = 0x22;
    I2caRegs.I2CMDR.all = 0x6E20;                 /* STT, STP, MST, TRX, IRS */
    while(I2caRegs.I2CFFTX.bit.TXFFST > 0) {
    }
    I2caRegs.I2CDXR = 0x33;
    I2caRegs.I2CDXR = 0x44;
    while(I2caRegs.I2CMDR.bit.STP) {
    }
    /* set address, repeated START, read 4 */
    I2caRegs.I2CCNT = 2;
    I2caRegs.I2CDXR = 0x01;
    I2caRegs.I2CDXR = 0x23;
    I2caRegs.I2CMDR.all = 0x2620;                 /* STT, MST, TRX: no stop */
    while(!I2caRegs.I2CSTR.bit.ARDY) {
    }
    I2caRegs.I2CCNT = 4;
    I2caRegs.I2CMDR.all = 0x2C20;                 /* STT, STP, MST, receive */
    while(I2caRegs.I2CMDR.bit.STP) {
    }
    for(i = 0; i < 4; i++) {
        d[i] = I2caRegs.I2CDRR;
    }
    /* NACK from an absent device */
    I2caRegs.I2CSAR = 0x33;
    I2caRegs.I2CCNT = 1;
    I2caRegs.I2CDXR = 0;
    I2caRegs.I2CMDR.all = 0x6E20;
    while(I2caRegs.I2CMDR.bit.STP) {
    }
    return ((Uint32)d[0] << 24) | ((Uint32)d[1] << 16) | (d[2] << 8) | d[3] ^ (I2caRegs.I2CSTR.bit.NACK ? 0 : 0xFF);
}

int main(void)
{
    sys_init_90mhz();
    pie_init();
    EALLOW;
    SysCtrlRegs.PCLKCR0.bit.SCIAENCLK = 1;
    SysCtrlRegs.PCLKCR0.bit.SCIBENCLK = 1;
    SysCtrlRegs.PCLKCR0.bit.SPIAENCLK = 1;
    SysCtrlRegs.PCLKCR0.bit.I2CAENCLK = 1;
    PieVectTable.SCIRXINTA = &scia_rx_isr;
    GpioCtrlRegs.GPAMUX2.bit.GPIO28 = 1;          /* SCIRXDA */
    GpioCtrlRegs.GPAMUX2.bit.GPIO29 = 1;          /* SCITXDA */
    EDIS;
    SciaRegs.SCICCR.all = 0x0007;
    SciaRegs.SCICTL1.all = 0x0003;
    SciaRegs.SCIHBAUD = 0;
    SciaRegs.SCILBAUD = 23;                       /* 22.5 MHz / (24 x 8) = 117 kbaud */
    SciaRegs.SCICTL2.bit.RXBKINTENA = 1;
    SciaRegs.SCICTL1.all = 0x0023;
    PieCtrlRegs.PIEIER9.bit.INTx1 = 1;
    IER |= M_INT9;
    EINT;
    sci_puts("F28069 SCI up\r\n");
    results[0] = sci_loopback();
    results[1] = spi_loopback();
    results[2] = i2c_fram();
    while(rx_count < 3) {
    }
    results[3] = rx_count;
    results[4] = rx_last;
    finish();
    return 0;
}
