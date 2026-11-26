/* F28M35x M3 peripheral test (GNU Arm, no libraries). Results in r[] (checked by run_tests.py):
 * r[0] uCRC CRC32 of "123456789" read through the RAM mirror, r[1] uCRC CRC16-P2 of the same,
 * r[2] uDMA control word after the UART0 TX transfer (mode stop), r[3] SSI0 loopback word,
 * r[4] I2C0 byte received by its own slave in loopback, r[5] I2C0 byte the master read back,
 * r[6] GPTM0 periodic interrupts after the run, r[7] uDMA memory-to-memory (auto) copy check,
 * r[8] done marker. UART0 prints "DMA:OK" through the uDMA. */
#include <stdint.h>
#define HWREG(a) (*(volatile uint32_t *)(a))

volatile uint32_t r[10];
volatile uint32_t timerIrqs;
static const char msg[] = "DMA:OK\r\n";
static uint32_t table[256] __attribute__((aligned(1024)));
static uint32_t srcbuf[8], dstbuf[8];
static char text[] = "123456789";

void timer0a_isr(void)
{
    HWREG(0x40030024) = 1;      /* GPTMICR TATO */
    timerIrqs++;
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

static uint32_t crc_mirror(uint32_t type)
{
    HWREG(0x400FB600) = type;
    HWREG(0x400FB604) = 1;              /* clear */
    volatile uint8_t *p = (volatile uint8_t *)((uint32_t)text - 0x20000000 + 0x24000000);
    for(int i = 0; i < 9; i++) {
        (void)p[i];
    }
    return HWREG(0x400FB608);
}

int main(void)
{
    HWREG(0xE000ED08) = (uint32_t)vectors;
    HWREG(0x400FB980) = 0xA5A5A5A5;
    HWREG(0x400FB804) = 15;
    HWREG(0x400FB800) = 3;
    HWREG(0x400FB80C) = 0;
    HWREG(0x400FB810) = 1;              /* M3 75 MHz */

    r[0] = crc_mirror(3);
    r[1] = crc_mirror(2);

    /* UART0 at 115200, TX through uDMA channel 9 (UART0 TX, mapping 0) */
    HWREG(0x4000C024) = 40;
    HWREG(0x4000C028) = 44;
    HWREG(0x4000C02C) = 0x70;
    HWREG(0x4000C030) = 0x301;
    HWREG(0x400FF004) = 1;              /* MASTEN */
    HWREG(0x400FF008) = (uint32_t)table;
    table[9 * 4 + 0] = (uint32_t)&msg[sizeof(msg) - 2];     /* source end */
    table[9 * 4 + 1] = 0x4000C000;                          /* UARTDR */
    table[9 * 4 + 2] = (3u << 30) | (0u << 28) | (0u << 26) | (0u << 24) | (2u << 14) | ((sizeof(msg) - 2) << 4) | 1u;
    HWREG(0x4000C048) = 2;              /* TXDMAE */
    HWREG(0x400FF028) = 1u << 9;        /* ENASET: the UART request starts it */
    for(volatile int d = 0; d < 1000; d++) {
    }
    r[2] = table[9 * 4 + 2];

    /* uDMA auto memory-to-memory, channel 30 (software) */
    for(int i = 0; i < 8; i++) {
        srcbuf[i] = 0x11111111u * (uint32_t)(i + 1);
    }
    table[30 * 4 + 0] = (uint32_t)&srcbuf[7];
    table[30 * 4 + 1] = (uint32_t)&dstbuf[7];
    table[30 * 4 + 2] = (2u << 30) | (2u << 28) | (2u << 26) | (2u << 24) | (3u << 14) | (7u << 4) | 2u;
    HWREG(0x400FF028) = 1u << 30;
    HWREG(0x400FF014) = 1u << 30;       /* SWREQ */
    r[7] = (dstbuf[0] == 0x11111111u && dstbuf[7] == 0x88888888u) ? 1 : 0;

    /* SSI0 loopback, 16-bit frames */
    HWREG(0x40008004) = 0;
    HWREG(0x40008000) = 0x000F;
    HWREG(0x40008004) = 0x3;            /* LBM, SSE */
    HWREG(0x40008008) = 0xBEEF;
    while(!(HWREG(0x4000800C) & 4)) {
    }
    r[3] = HWREG(0x40008008);

    /* I2C0 master to its own slave (loopback) */
    HWREG(0x40020020) = 0x31;           /* LPBK, MFE, SFE */
    HWREG(0x40020800) = 0x3C;           /* SOAR */
    HWREG(0x40020000) = 0x3C << 1;      /* write */
    HWREG(0x40020008) = 0x5A;
    HWREG(0x40020004) = 0x3;            /* START, RUN */
    while(!(HWREG(0x40020804) & 1)) {   /* RREQ */
    }
    r[4] = HWREG(0x40020808);
    HWREG(0x40020004) = 0x4;            /* STOP */
    HWREG(0x40020000) = (0x3C << 1) | 1;    /* read */
    HWREG(0x40020004) = 0x7;            /* START, RUN, STOP */
    while(!(HWREG(0x40020804) & 2)) {   /* TREQ */
    }
    HWREG(0x40020808) = 0xA5;
    while(HWREG(0x40020004) & 1) {
    }
    r[5] = HWREG(0x40020008);

    /* GPTM0 32-bit periodic, 1 ms */
    HWREG(0x4003000C) = 0;
    HWREG(0x40030000) = 0;
    HWREG(0x40030004) = 2;
    HWREG(0x40030028) = 75000 - 1;
    HWREG(0x40030018) = 1;
    HWREG(0xE000E100) = 1u << 19;       /* Timer 0A */
    HWREG(0x4003000C) = 1;
    r[8] = 0x600D;
    for(;;) {
        r[6] = timerIrqs;
    }
}

__attribute__((section(".vectors"), used)) void (*const vectors[16 + 96])(void) = {
    (void (*)(void))0x20008000, (void (*)(void))entry,
    [2 ... 16 + 95] = default_isr,
    [16 + 19] = timer0a_isr,
};
