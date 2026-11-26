/* F28M35x D_CAN test (M3). r[0] CAN0 loopback: data received in object 2, r[1] its MCTL (NewDat, DLC),
 * r[2] CAN1 data received from CAN0 over the CAN hub, r[3] CAN1 INT0 interrupts, r[4] CAN1 Int0ID seen
 * in the ISR, r[5] CAN0 ES after the transmissions (TxOK), r[6] done. */
#include <stdint.h>
#define HWREG(a) (*(volatile uint32_t *)(a))
#define CAN0 0x40070000u
#define CAN1 0x40074000u

volatile uint32_t r[8];

static void obj(uint32_t can, int n, uint32_t arb, uint32_t mctl, uint32_t a, uint32_t b)
{
    HWREG(can + 0x110) = a;
    HWREG(can + 0x114) = b;
    HWREG(can + 0x10C) = mctl;
    HWREG(can + 0x108) = arb;
    HWREG(can + 0x104) = 0;
    HWREG(can + 0x100) = (1u << 23) | (1u << 22) | (1u << 21) | (1u << 20) | (1u << 17) | (1u << 16) | (uint32_t)n;
}

static void readobj(uint32_t can, int n)
{
    HWREG(can + 0x120) = (1u << 22) | (1u << 21) | (1u << 20) | (1u << 19) | (1u << 18) | (1u << 17) | (1u << 16) | (uint32_t)n;
}

void can1_isr(void)
{
    uint32_t id = HWREG(CAN1 + 0x10) & 0xFFFF;
    r[4] = id;
    if(id >= 1 && id <= 32) {
        readobj(CAN1, (int)id);
        r[2] = HWREG(CAN1 + 0x130);
    }
    r[3]++;
}

void default_isr(void)
{
    for(;;) {
    }
}

int main(void);
__attribute__((section(".entry"), naked)) void entry(void)
{
    __asm volatile("ldr sp, =0x20008000\n b main");
}

extern void (*const vectors[])(void);

int main(void)
{
    HWREG(0xE000ED08) = (uint32_t)vectors;
    /* CAN0: test mode, internal loopback */
    HWREG(CAN0) = 0x41 | 0x80;                  /* Init, CCE, Test */
    HWREG(CAN0 + 0x14) = 1u << 4;               /* LBack */
    obj(CAN0, 2, (1u << 31) | (0x123u << 18), (1u << 7) | 4, 0, 0);                  /* RX, EoB */
    obj(CAN0, 1, (1u << 31) | (1u << 29) | (0x123u << 18), 4, 0x78563412, 0);         /* TX */
    HWREG(CAN0) = 0x80;                         /* leave Init (test mode kept) */
    HWREG(CAN0 + 0x100) = (1u << 23) | (1u << 18) | 1;                                /* TxRqst object 1 */
    readobj(CAN0, 2);
    r[0] = HWREG(CAN0 + 0x130);
    r[1] = HWREG(CAN0 + 0x12C);

    /* CAN0 normal mode to CAN1 (receive object 5 with interrupt) */
    HWREG(CAN0) = 0x41;
    HWREG(CAN0 + 0x14) = 0;
    HWREG(CAN0) = 0x00;
    HWREG(CAN1) = 0x41;
    obj(CAN1, 5, (1u << 31) | (0x2A5u << 18), (1u << 7) | (1u << 10) | 8, 0, 0);      /* RxIE */
    HWREG(CAN1) = 0x02;                         /* IE0 */
    HWREG(0xE000E108) = 1u << (66 - 64);        /* CAN1 INT0 */
    obj(CAN0, 3, (1u << 31) | (1u << 29) | (0x2A5u << 18), 8, 0xDDCCBBAA, 0x11223344);
    HWREG(CAN0 + 0x100) = (1u << 23) | (1u << 18) | 3;
    for(volatile int d = 0; d < 1000; d++) {
    }
    r[5] = HWREG(CAN0 + 0x04);
    r[6] = 0x600D;
    for(;;) {
    }
}

__attribute__((section(".vectors"), used)) void (*const vectors[16 + 96])(void) = {
    (void (*)(void))0x20008000, (void (*)(void))entry,
    [2 ... 16 + 95] = default_isr,
    [16 + 66] = can1_isr,
};
