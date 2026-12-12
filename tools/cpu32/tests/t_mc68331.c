/*
 * MC68331 register-level test (platforms/cpus/mc68331.repl): clock, SCI output, PIT and GPT interrupts, a QSPI queue
 * with no device (reads $FFFF), CPU32 instructions (TBLU, CHK2 with signed and unsigned bounds, LPSTOP).
 * Results go to `results` (the start of RAM, 0x100000).
 *
 * run: 0.2
 * expect: 0x100000=0x7
 * expect: 0x100004=0x7F08
 * expect: 0x100010=0x68A
 * expect: 0x100014=0x2
 * expect: 0x100018=0x00FF00FF
 * expect: 0x10001C=0x81
 * expect: 0x100024=0xC0DE
 * expect: 0x100028=0x600DF00D
 * expect-min: 0x100008=300
 * expect-min: 0x10000C=600
 * expect-min: 0x100020=19
 * expect-uart: CPU32 OK\ndone\n
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "mc68331.h"

struct results {
    uint32_t steps;             /* 0x00: steps done */
    uint32_t clock;             /* 0x04: SYNCR read back */
    uint32_t pit;               /* 0x08: PIT interrupts */
    uint32_t oc2;               /* 0x0C: GPT OC2 interrupts */
    uint32_t tbl;               /* 0x10: TBLU result */
    uint32_t chk2;              /* 0x14: CHK2 traps (expect 2 of 4) */
    uint32_t qspi;              /* 0x18: RR[0] << 16 | RR[1] */
    uint32_t spif;              /* 0x1C: SPSR after the queue */
    uint32_t pin;               /* 0x20: OC2 pin toggles seen */
    uint32_t lpstop;            /* 0x24: 0xC0DE after LPSTOP woke on the PIT */
    uint32_t done;              /* 0x28: 0x600DF00D */
};

__attribute__((section(".results"))) volatile struct results results;

static volatile uint32_t chk_traps;

void exception_handler(uint32_t vector)
{
    switch(vector) {
    case 6:                     /* CHK/CHK2 */
        chk_traps++;
        break;
    case 0x40:                  /* PIT (PICR PIV) */
        results.pit++;
        break;
    case 0x55:                  /* GPT IVBA 5, source 5: OC2 */
        results.oc2++;
        TFLG1 = (uint8_t)~0x10; /* clear OC2F (write 0) */
        TOC2 = TOC2 + 1000;
        break;
    }
}

static void putc_sci(char c)
{
    while(!(SCSR & 0x0100)) {
    }
    SCDR = (uint8_t)c;
}

static void puts_sci(const char *s)
{
    while(*s) {
        putc_sci(*s++);
    }
}

static int chk2_signed(int32_t v)
{
    static const int32_t bounds[2] = { -100, 100 };
    int32_t before = chk_traps;
    __asm__ volatile("chk2.l %0, %1" : : "m"(bounds), "d"(v) : "cc");
    return chk_traps != before;
}

static int chk2_unsigned(uint8_t v)
{
    static const uint8_t bounds[2] = { 0x10, 0xF0 };
    int32_t before = chk_traps;
    __asm__ volatile("chk2.b %0, %1" : : "m"(bounds), "d"(v) : "cc");
    return chk_traps != before;
}

int main(void)
{
    SYPCR = 0x00;                                   /* watchdog off (write once) */
    SYNCR = 0x7F00;                                 /* X = 1, Y = 63: 16.78 MHz */
    results.clock = SYNCR;
    results.steps = 1;

    SCCR0 = 55;                                     /* 16.78 MHz / (32 x 55) = 9532 baud */
    SCCR1 = 0x000C;                                 /* TE, RE */
    puts_sci("CPU32 OK\n");
    results.steps = 2;

    /* TBLU.W: entry 163, fraction $80 between 1669 and 1679 -> 1674 (CPU32RM 4.6.1) */
    static const uint16_t table[2] = { 1669, 1679 };
    uint32_t x = 0xA380;
    __asm__ volatile("tblu.w (%1), %0" : "+d"(x) : "a"(table - 163));
    results.tbl = x;
    results.steps = 3;

    results.chk2 = chk2_signed(-50) + chk2_signed(150) + chk2_unsigned(0x80) + chk2_unsigned(0x05);
    results.steps = 4;

    /* PIT: level 6, vector $40, modulus 4 -> 4 x 4 / 32768 s = 488 us */
    PICR = 0x0640;
    PITR = 4;
    /* GPT: TCNT at 16.78 MHz / 4, OC2 every 1000 counts, toggling PGP4; level 5, IVBA 5 */
    GPTMCR = 0x0002;                                /* IARB 2 */
    GPT_ICR = 0x0550;
    DDRGP = 0x10;
    TCTL1 = 0x01;                                   /* OM2:OL2 = 01: toggle */
    TOC2 = TCNT + 1000;
    TMSK2 = 0x00;                                   /* CPR 000: system clock / 4 */
    TMSK1 = 0x10;                                   /* OC2I */
    SIMCR = (SIMCR & ~0xF) | 0xF;                   /* SIM IARB 15 */
    __asm__ volatile("andi.w #0xF8FF, %sr");
    uint8_t last = PORTGP & 0x10;
    while(results.oc2 < 20) {
        uint8_t now = PORTGP & 0x10;
        if(now != last) {
            results.pin++;
            last = now;
        }
    }
    results.steps = 5;

    /* QSPI: two 8-bit transfers, no device -> $FF */
    QSPI_TR(0) = 0x5A;
    QSPI_TR(1) = 0xA5;
    QSPI_CR(0) = 0x80;
    QSPI_CR(1) = 0x00;
    SPCR0 = 0x8008;                                 /* master, SPBR 8 */
    SPCR2 = 0x0100;                                 /* ENDQP 1, NEWQP 0 */
    SPCR1 = 0x8000;                                 /* SPE */
    while(!(SPSR & 0x80)) {
    }
    results.qspi = (uint32_t)QSPI_RR(0) << 16 | QSPI_RR(1);
    results.spif = SPSR;
    results.steps = 6;

    /* LPSTOP until the next PIT interrupt */
    uint32_t p = results.pit;
    __asm__ volatile("lpstop #0x2000");
    results.lpstop = results.pit != p ? 0xC0DE : 0xBAD;
    results.steps = 7;

    puts_sci("done\n");
    results.done = 0x600DF00D;
    for(;;) {
    }
}
