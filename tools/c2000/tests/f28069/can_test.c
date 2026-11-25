/* eCAN-A test. Part A in self-test mode (CANMC.STM): transmit priority (TPL), acceptance mask
 * (LAM, AME), standard and extended IDs, data byte order, mailbox interrupt and MIV, remote
 * request answered by an auto-answer mailbox (AAM), lost message (RML), time stamps.
 * Part B on the bus (STM = 0): mailbox 4 sends ID 0x300, mailbox 20 waits for the other node's
 * frame (two machines on a CANHub; alone it times out with 0xDEAD). Both nodes use the same ID,
 * which a real bus would reject (identical arbitration fields); the model has no arbitration. */
#include "common.h"

static volatile Uint16 isr_count, first_miv = 0xFF;

static interrupt void ecan0_isr(void)
{
    Uint16 miv = ECanaRegs.CANGIF0.all & 0x1F;
    if(first_miv == 0xFF) {
        first_miv = miv;
    }
    isr_count++;
    ECanaRegs.CANRMP.all = 1UL << miv;      /* clear by writing 1 */
    ECanaRegs.CANTA.all = 1UL << miv;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP9;
}

#define STD(id) ((Uint32)(id) << 18)
#define IDE 0x80000000UL
#define AME 0x40000000UL
#define AAM 0x20000000UL

static void config_mode(int on, Uint32 mc)
{
    EALLOW;
    ECanaRegs.CANMC.all = mc | (on ? 0x1000 : 0);
    while(((ECanaRegs.CANES.all >> 4) & 1) != (Uint32)on) {
    }
    EDIS;
}

static void mbox(Uint16 n, Uint32 id, Uint32 ctrl, Uint32 mdl, Uint32 mdh)
{
    volatile struct MBOX *m = &ECanaMboxes.MBOX0 + n;
    m->MSGID.all = id;
    m->MSGCTRL.all = ctrl;
    m->MDL.all = mdl;
    m->MDH.all = mdh;
}

static volatile struct MBOX *mb(Uint16 n)
{
    return &ECanaMboxes.MBOX0 + n;
}

static void wait_ta(Uint32 bits)
{
    while((ECanaRegs.CANTA.all & bits) != bits) {
    }
}

void main(void)
{
    Uint32 t;
    sys_init_90mhz();
    pie_init();
    EALLOW;
    SysCtrlRegs.PCLKCR0.bit.ECANAENCLK = 1;
    PieVectTable.ECAN0INTA = ecan0_isr;
    EDIS;

    /* 500 kbit/s at 90 MHz: 45 MHz / (6 x 15 TQ) */
    config_mode(1, 0x2000);
    EALLOW;
    ECanaRegs.CANBTC.all = (5UL << 16) | (10 << 3) | 2;
    EDIS;
    config_mode(0, 0x2000 | 0x40);      /* eCAN mode, self test */

    /* ---- part A ---- */
    ECanaRegs.CANME.all = 0;
    mbox(0, STD(0x123), 8, 0x11223344, 0x55667788);
    mbox(1, STD(0x456), (5 << 8) | 2, 0xA1B20000, 0);
    mbox(2, IDE | 0x1ABCDE, 1, 0x5A000000, 0);
    mbox(3, AAM | STD(0x2AA), 4, 0xCAFEBABE, 0);
    mbox(16, AME | STD(0x120), 0, 0, 0);
    mbox(17, STD(0x456), 0, 0, 0);
    mbox(18, IDE | 0x1ABCDE, 0, 0, 0);
    mbox(19, STD(0x2AA), 0x10, 0, 0);               /* remote request */
    ECanaLAMRegs.LAM16.all = STD(0x00F);
    ECanaRegs.CANMD.all = 0x000F0000;
    ECanaRegs.CANME.all = 0x000F000F;
    EALLOW;
    ECanaRegs.CANMIM.all = 0x00030000;              /* interrupts for 16 and 17, line 0 */
    ECanaRegs.CANGIM.all = 1;                       /* I0EN */
    EDIS;
    ECanaRegs.CANMIL.all = 0;
    PieCtrlRegs.PIEIER9.bit.INTx5 = 1;
    IER |= M_INT9;
    EINT;

    ECanaRegs.CANTRS.all = 0x00000003;              /* 0 and 1 together: 1 has the higher TPL */
    wait_ta(3);
    while(isr_count < 2) {
    }
    ECanaRegs.CANTA.all = 3;
    ECanaRegs.CANTRS.all = 0x00080004;              /* extended frame and the remote request */
    wait_ta(4);
    while((ECanaRegs.CANRMP.all & 0x000C0000) != 0x000C0000) {
    }

    results[0] = mb(16)->MDL.all;
    results[1] = mb(16)->MDH.all;
    results[2] = mb(16)->MSGID.all;
    results[3] = (mb(17)->MDL.all & 0xFFFF0000) | (mb(17)->MSGCTRL.all & 0xF);
    results[4] = first_miv;
    results[5] = mb(19)->MDL.all;
    results[6] = mb(18)->MDL.all >> 24 | (mb(18)->MSGID.all & IDE ? 0x100 : 0);
    results[7] = isr_count;
    t = ECanaMOTSRegs.MOTS16 - ECanaMOTSRegs.MOTS17;
    results[8] = (t > 0 && t < 1000) ? 1 : 0;       /* 17 (sent first) has the earlier stamp */

    /* lost message: 16 still pending (interrupt off), overwrite it */
    EALLOW;
    ECanaRegs.CANMIM.all = 0;
    EDIS;
    ECanaRegs.CANTA.all = 0xFFFFFFFF;
    mb(0)->MDL.all = 0x99999999;
    ECanaRegs.CANTRS.all = 1;
    wait_ta(1);
    ECanaRegs.CANTRS.all = 1;
    ECanaRegs.CANTA.all = 1;
    wait_ta(1);
    results[9] = ECanaRegs.CANRML.all;
    results[10] = mb(16)->MDL.all;

    /* ---- part B: on the bus ---- */
    DINT;
    config_mode(1, 0x2000);
    config_mode(0, 0x2000);
    ECanaRegs.CANME.all = 0;
    ECanaRegs.CANRMP.all = 0xFFFFFFFF;
    ECanaRegs.CANTA.all = 0xFFFFFFFF;
    mbox(4, STD(0x300), 4, 0x0B0B0B0B, 0);
    mbox(20, STD(0x300), 0, 0, 0);
    ECanaRegs.CANMD.all = 0x00100000;
    ECanaRegs.CANME.all = 0x00100010;
    ECanaRegs.CANTRS.all = 0x10;
    for(t = 0; t < 200000 && !((ECanaRegs.CANRMP.all & 0x00100000) && (ECanaRegs.CANTA.all & 0x10)); t++) {
    }
    results[11] = (ECanaRegs.CANRMP.all & 0x00100000) ? mb(20)->MDL.all : 0xDEAD;
    results[12] = ECanaRegs.CANTA.all;
    finish();
}
