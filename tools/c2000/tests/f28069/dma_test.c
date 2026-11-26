/* DMA and McBSP test.
 * CH1: 32-bit one-shot RAM copy (4 bursts of 16 longs: BURST_SIZE counts 16-bit words, so 31),
 *      software trigger, interrupt at the end.
 * CH2: 16-bit, one word per CPU timer 0 trigger, source wraps over 4 words.
 * CH3/CH4: McBSP-A in digital loopback fed and drained by DMA (MXEVTA / MREVTA).
 * McBSP polled: 24-bit word with sign extension (RJUST = 1), receive interrupt via MFFINT. */
#include "common.h"

#pragma DATA_SECTION(src32, "dmabuf")
#pragma DATA_SECTION(dst32, "dmabuf")
#pragma DATA_SECTION(pattern, "dmabuf")
#pragma DATA_SECTION(dst16, "dmabuf")
#pragma DATA_SECTION(txbuf, "dmabuf")
#pragma DATA_SECTION(rxbuf, "dmabuf")
static Uint32 src32[64], dst32[64];
static Uint16 pattern[4];
static Uint16 dst16[8];
static Uint16 txbuf[8], rxbuf[8];
static volatile Uint16 ch1_isr, mrint_count;

static interrupt void dma_ch1_isr(void)
{
    ch1_isr++;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP7;
}

static interrupt void mrint_isr(void)
{
    mrint_count++;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP6;
}

static void ch_setup(volatile struct CH_REGS *c, const void *src, volatile void *dst, Uint16 burst, Int16 sbs, Int16 dbs,
                     Uint16 transfer, Int16 sts, Int16 dts, Uint16 mode)
{
    c->CONTROL.all = 0x0004 | 0x0010 | 0x0080;  /* soft reset, clear PERINTFLG and errors */
    c->SRC_BEG_ADDR_SHADOW = (Uint32)src;
    c->SRC_ADDR_SHADOW = (Uint32)src;
    c->DST_BEG_ADDR_SHADOW = (Uint32)dst;
    c->DST_ADDR_SHADOW = (Uint32)dst;
    c->BURST_SIZE.all = burst;
    c->SRC_BURST_STEP = sbs;
    c->DST_BURST_STEP = dbs;
    c->TRANSFER_SIZE = transfer;
    c->SRC_TRANSFER_STEP = sts;
    c->DST_TRANSFER_STEP = dts;
    c->SRC_WRAP_SIZE = 0xFFFF;
    c->DST_WRAP_SIZE = 0xFFFF;
    c->SRC_WRAP_STEP = 0;
    c->DST_WRAP_STEP = 0;
    c->MODE.all = mode;
}

static void mcbsp_loopback(Uint16 wdlen_code, Uint16 rjust)
{
    McbspaRegs.SPCR2.all = 0;
    McbspaRegs.SPCR1.all = 0x8000 | (rjust << 13);      /* DLB */
    McbspaRegs.RCR2.all = wdlen_code << 5;
    McbspaRegs.RCR1.all = wdlen_code << 5;
    McbspaRegs.XCR2.all = wdlen_code << 5;
    McbspaRegs.XCR1.all = wdlen_code << 5;
    McbspaRegs.SRGR2.all = 0x2000 | 0x1000 | 31;         /* CLKSM, FSGM, FPER = 31 */
    McbspaRegs.SRGR1.all = 1;                            /* CLKG = LSPCLK / 2 */
    McbspaRegs.PCR.all = 0x0F00;
    McbspaRegs.SPCR2.bit.GRST = 1;
    McbspaRegs.SPCR1.bit.RRST = 1;
    McbspaRegs.SPCR2.bit.XRST = 1;
    McbspaRegs.SPCR2.bit.FRST = 1;
}

void main(void)
{
    Uint16 i;
    Uint32 sum = 0;
    sys_init_90mhz();
    pie_init();
    EALLOW;
    SysCtrlRegs.PCLKCR3.bit.DMAENCLK = 1;
    SysCtrlRegs.PCLKCR0.bit.MCBSPAENCLK = 1;
    PieVectTable.DINTCH1 = dma_ch1_isr;
    PieVectTable.MRINTA = mrint_isr;
    EDIS;
    PieCtrlRegs.PIEIER7.bit.INTx1 = 1;
    PieCtrlRegs.PIEIER6.bit.INTx5 = 1;
    IER |= M_INT7 | M_INT6;
    EINT;

    pattern[0] = 0x1111;
    pattern[1] = 0x2222;
    pattern[2] = 0x3333;
    pattern[3] = 0x4444;
    for(i = 0; i < 64; i++) {
        src32[i] = 0x01000000UL * i + 3 * i + 1;
        dst32[i] = 0;
    }

    EALLOW;
    DmaRegs.DMACTRL.bit.HARDRESET = 1;
    __asm(" NOP");
    /* ---- CH1: one-shot 32-bit copy ---- */
    ch_setup(&DmaRegs.CH1, src32, dst32, 31, 2, 2, 3, 2, 2,
             0x8000 | 0x4000 | 0x0400 | 0x0200 | 0x0100);    /* CHINTE, 32 bit, ONESHOT, end, PERINTE */
    DmaRegs.CH1.CONTROL.bit.RUN = 1;
    DmaRegs.CH1.CONTROL.bit.PERINTFRC = 1;
    EDIS;
    while(DmaRegs.CH1.CONTROL.bit.RUNSTS) {
    }
    for(i = 0; i < 64; i++) {
        sum = sum * 3 + dst32[i];
    }
    results[0] = sum;
    results[1] = dst32[63];
    while(!ch1_isr) {
    }
    results[2] = ch1_isr;

    /* ---- CH2: timer-triggered, source wraps every 4 bursts ---- */
    EALLOW;
    ch_setup(&DmaRegs.CH2, pattern, dst16, 0, 0, 0, 7, 1, 1, 0x0100 | 11);  /* PERINTE, TINT0 */
    DmaRegs.CH2.SRC_WRAP_SIZE = 3;
    DmaRegs.CH2.CONTROL.bit.RUN = 1;
    EDIS;
    CpuTimer0Regs.TCR.bit.TSS = 1;
    CpuTimer0Regs.PRD.all = 899;                     /* 10 us */
    CpuTimer0Regs.TCR.bit.TRB = 1;
    CpuTimer0Regs.TCR.bit.TIE = 1;                  /* TINT0 also triggers the DMA (PIE 1.7 stays off) */
    CpuTimer0Regs.TCR.bit.TSS = 0;
    while(DmaRegs.CH2.CONTROL.bit.RUNSTS) {
    }
    CpuTimer0Regs.TCR.bit.TSS = 1;
    sum = 0;
    for(i = 0; i < 8; i++) {
        sum = sum * 5 + dst16[i];
    }
    results[3] = sum;
    results[4] = ((Uint32)dst16[4] << 16) | dst16[7];
    results[5] = DmaRegs.CH2.TRANSFER_COUNT | ((Uint32)DmaRegs.CH2.SRC_WRAP_COUNT << 16);

    /* ---- CH3/CH4: McBSP loopback through DMA ---- */
    for(i = 0; i < 8; i++) {
        txbuf[i] = 0xA000 + i * 0x111;
        rxbuf[i] = 0;
    }
    McbspaRegs.SPCR2.all = 0;
    McbspaRegs.SPCR1.all = 0;
    EALLOW;
    ch_setup(&DmaRegs.CH4, (const void *)&McbspaRegs.DRR1.all, rxbuf, 0, 0, 0, 7, 0, 1, 0x0100 | 15);
    ch_setup(&DmaRegs.CH3, txbuf, &McbspaRegs.DXR1.all, 0, 0, 0, 7, 1, 0, 0x0100 | 14);
    DmaRegs.CH4.CONTROL.bit.RUN = 1;
    DmaRegs.CH3.CONTROL.bit.RUN = 1;
    EDIS;
    mcbsp_loopback(2, 0);                            /* 16 bit; XRST rising starts CH3 */
    while(DmaRegs.CH4.CONTROL.bit.RUNSTS) {
    }
    sum = 0;
    for(i = 0; i < 8; i++) {
        sum = sum * 7 + rxbuf[i];
    }
    results[6] = sum;
    results[7] = rxbuf[7];

    /* ---- McBSP polled, 24 bit, sign extension, RX interrupt ---- */
    McbspaRegs.MFFINT.all = 0x0004;                  /* RINT */
    mcbsp_loopback(4, 1);
    while(!McbspaRegs.SPCR2.bit.XRDY) {
    }
    McbspaRegs.DXR2.all = 0x0080;
    McbspaRegs.DXR1.all = 0x0001;
    while(!McbspaRegs.SPCR1.bit.RRDY) {
    }
    results[8] = ((Uint32)McbspaRegs.DRR2.all << 16) | McbspaRegs.DRR1.all;
    results[9] = McbspaRegs.SPCR1.bit.RRDY;
    while(!mrint_count) {
    }
    results[10] = mrint_count;
    finish();
}
