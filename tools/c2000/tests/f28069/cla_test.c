/* CLA test: task 1 (C, forced by MIFRC), task 2 (assembly pipeline probes, forced), task 8
 * (C, triggered by CPU timer 0 through MPISRCSEL1). End-of-task interrupts CLA1_INT1/2 and the
 * LVF interrupt are counted by the C28x. */
#include "common.h"
#include "cla_shared.h"

#pragma DATA_SECTION(cla_in, "CpuToCla1MsgRAM")
ClaIn cla_in;
#pragma DATA_SECTION(cla_out, "Cla1ToCpuMsgRAM")
ClaOut cla_out;

extern __interrupt void Cla1Task1(void);
extern __interrupt void Cla1Task2(void);
extern __interrupt void Cla1Task8(void);

static volatile Uint16 int1, int2, lvf;

static interrupt void cla1_isr(void) { int1++; PieCtrlRegs.PIEACK.all = PIEACK_GROUP11; }
static interrupt void cla2_isr(void) { int2++; PieCtrlRegs.PIEACK.all = PIEACK_GROUP11; }
static interrupt void lvf_isr(void) { lvf++; PieCtrlRegs.PIEACK.all = PIEACK_GROUP12; }

static Uint32 bits(float f)
{
    union { float f; Uint32 u; } c;
    c.f = f;
    return c.u;
}

void main(void)
{
    Uint16 i;
    static const float arr[8] = { 1.5f, -2.25f, 3.0f, 0.5f, -7.75f, 4.125f, 2.0f, -0.5f };
    sys_init_90mhz();
    pie_init();
    EALLOW;
    SysCtrlRegs.PCLKCR3.bit.CLA1ENCLK = 1;
    PieVectTable.CLA1_INT1 = cla1_isr;
    PieVectTable.CLA1_INT2 = cla2_isr;
    PieVectTable.LVF = lvf_isr;
    EDIS;
    PieCtrlRegs.PIEIER11.bit.INTx1 = 1;
    PieCtrlRegs.PIEIER11.bit.INTx2 = 1;
    PieCtrlRegs.PIEIER12.bit.INTx7 = 1;
    IER |= M_INT11 | M_INT12;
    EINT;

    cla_in.a = 7.5f;
    cla_in.b = 2.5f;
    cla_in.c = -1.25f;
    for(i = 0; i < 8; i++) {
        cla_in.arr[i] = arr[i];
    }
    cla_in.n = -1234567L;
    cla_in.u = 0xDEADBEEFUL;
    cla_in.src[0] = 11.0f;
    cla_in.src[1] = 22.0f;

    EALLOW;
    Cla1Regs.MVECT1 = (Uint16)((Uint32)&Cla1Task1 - 0x9000);
    Cla1Regs.MVECT2 = (Uint16)((Uint32)&Cla1Task2 - 0x9000);
    Cla1Regs.MVECT8 = (Uint16)((Uint32)&Cla1Task8 - 0x9000);
    Cla1Regs.MMEMCFG.all = 0x0001 | 0x0010 | 0x0100;     /* PROGE, RAM0E, RAM0CPUE */
    Cla1Regs.MPISRCSEL1.all = 0x25555555UL;              /* task 8 <- TINT0, others software only */
    Cla1Regs.MIER.all = 0x0083;
    Cla1Regs.MIFRC.all = 0x0001;
    EDIS;
    while(int1 == 0) {
    }
    EALLOW;
    Cla1Regs.MIFRC.all = 0x0002;
    EDIS;
    while(int2 == 0) {
    }

    /* task 8 from CPU timer 0, 5 periods */
    CpuTimer0Regs.TCR.bit.TSS = 1;
    CpuTimer0Regs.PRD.all = 8999;                    /* 100 us */
    CpuTimer0Regs.TCR.bit.TRB = 1;
    CpuTimer0Regs.TCR.bit.TIE = 1;
    CpuTimer0Regs.TCR.bit.TSS = 0;
    while(cla_out.ticks < 5) {
    }
    CpuTimer0Regs.TCR.bit.TSS = 1;

    for(i = 0; i < 8; i++) {
        results[i] = bits(cla_out.f[i]);
    }
    for(i = 0; i < 6; i++) {
        results[8 + i] = cla_out.i[i];
    }
    for(i = 0; i < 10; i++) {
        results[14 + i] = cla_out.pipe[i];
    }
    results[24] = int1 | ((Uint32)int2 << 8) | ((Uint32)lvf << 16);
    results[25] = cla_out.ticks;
    results[26] = Cla1Regs.MIRUN.all | ((Uint32)Cla1Regs.MIOVF.all << 16);
    finish();
}
