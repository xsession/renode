#include "common.h"

volatile Uint32 results[32];
volatile Uint16 done;

static interrupt void default_isr(void)
{
    results[31]++;
    PieCtrlRegs.PIEACK.all = 0xFFFF;
}

void sys_init_90mhz(void)
{
    EALLOW;
    SysCtrlRegs.WDCR = 0x0068;                 /* disable the watchdog */
    SysCtrlRegs.PLLSTS.bit.DIVSEL = 0;
    SysCtrlRegs.PLLSTS.bit.MCLKOFF = 1;
    SysCtrlRegs.PLLCR.bit.DIV = 18;            /* 10 MHz INTOSC1 x 18 / 2 = 90 MHz */
    while(SysCtrlRegs.PLLSTS.bit.PLLLOCKS != 1) {
    }
    SysCtrlRegs.PLLSTS.bit.MCLKOFF = 0;
    SysCtrlRegs.PLLSTS.bit.DIVSEL = 2;
    SysCtrlRegs.LOSPCP.all = 2;                /* LSPCLK = 22.5 MHz */
    EDIS;
}

void pie_init(void)
{
    Uint16 i;
    Uint32 *v = (Uint32 *)&PieVectTable;
    DINT;
    IER = 0;
    IFR = 0;
    PieCtrlRegs.PIECTRL.bit.ENPIE = 0;
    EALLOW;
    for(i = 0; i < 128; i++) {
        v[i] = (Uint32)default_isr;
    }
    EDIS;
    PieCtrlRegs.PIEIER1.all = 0;
    PieCtrlRegs.PIEIFR1.all = 0;
    PieCtrlRegs.PIECTRL.bit.ENPIE = 1;
}

void finish(void)
{
    done = 0xD0E;
    __asm(" ESTOP0");
    for(;;) {
    }
}
