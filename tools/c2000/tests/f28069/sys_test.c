/* System test: PLL to 90 MHz, CPU timers 0/1 through PIE and INT13, GPIO34 toggled in the
 * Timer0 ISR, XINT1 on GPIO12 (rising edges driven by the test script), IDLE wake-up. */
#include "common.h"

static volatile Uint32 t0, t1, x1, toggles;

static interrupt void timer0_isr(void)
{
    t0++;
    GpioDataRegs.GPBTOGGLE.bit.GPIO34 = 1;
    toggles++;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;
}

static interrupt void timer1_isr(void)
{
    t1++;
}

static interrupt void xint1_isr(void)
{
    x1++;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;
}

int main(void)
{
    sys_init_90mhz();
    pie_init();
    EALLOW;
    PieVectTable.TINT0 = &timer0_isr;
    PieVectTable.TINT1 = &timer1_isr;
    PieVectTable.XINT1 = &xint1_isr;
    GpioCtrlRegs.GPBMUX1.bit.GPIO34 = 0;
    GpioCtrlRegs.GPBDIR.bit.GPIO34 = 1;
    GpioCtrlRegs.GPAMUX1.bit.GPIO12 = 0;
    GpioCtrlRegs.GPADIR.bit.GPIO12 = 0;
    GpioIntRegs.GPIOXINT1SEL.bit.GPIOSEL = 12;
    EDIS;
    XIntruptRegs.XINT1CR.bit.POLARITY = 1;      /* rising edge */
    XIntruptRegs.XINT1CR.bit.ENABLE = 1;

    CpuTimer0Regs.TCR.bit.TSS = 1;
    CpuTimer0Regs.PRD.all = 90000 - 1;          /* 1 ms at 90 MHz */
    CpuTimer0Regs.TPR.all = 0;
    CpuTimer0Regs.TPRH.all = 0;
    CpuTimer0Regs.TCR.all = 0x4020;             /* TIE, TRB, running */
    CpuTimer1Regs.TCR.bit.TSS = 1;
    CpuTimer1Regs.PRD.all = 900 - 1;            /* 100 x 10 us with prescaler 10 */
    CpuTimer1Regs.TPR.all = 9;
    CpuTimer1Regs.TCR.all = 0x4020;

    PieCtrlRegs.PIEIER1.bit.INTx7 = 1;          /* TINT0 */
    PieCtrlRegs.PIEIER1.bit.INTx4 = 1;          /* XINT1 */
    IER |= M_INT1 | M_INT13;
    EINT;

    while(t0 < 20) {
        __asm(" IDLE");                         /* sleep until the next interrupt */
    }
    DINT;
    results[0] = t0;
    results[1] = t1;
    results[2] = x1;
    results[3] = toggles;
    results[4] = GpioDataRegs.GPBDAT.bit.GPIO34;
    results[5] = SysCtrlRegs.PLLCR.bit.DIV | ((Uint32)SysCtrlRegs.PLLSTS.bit.DIVSEL << 8);
    results[6] = CpuTimer0Regs.TCR.bit.TIF;
    finish();
    return 0;
}
