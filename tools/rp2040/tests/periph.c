/* Bare-metal RP2040 register test (no Pico SDK; crt0.S + rp2040.ld): SIO divider, spinlocks, interpolator,
 * GPIO through SIO, timer alarm interrupt, DMA memory copy, PIO (pull / mov isr, ~osr / push), ADC, UART0 and
 * launching core 1 through the FIFO protocol of the boot ROM. Results in r[], r[0] = last step done.
 * The script sets ADC input 0 to 1.65 V. */
#include <stdint.h>

#define REG(a) (*(volatile uint32_t *)(a))
#define SET(a) REG((a) + 0x2000)
#define CLR(a) REG((a) + 0x3000)
#define RESETS 0x4000C000
#define SIO 0xD0000000
#define TIMER 0x40054000
#define IO_BANK0 0x40014000
#define UART0 0x40034000
#define DMA 0x50000000
#define PIO0 0x50200000
#define ADC 0x4004C000
#define NVIC_ISER REG(0xE000E100)

volatile uint32_t r[16];
volatile uint32_t alarms;
volatile uint32_t core1_word;
static uint32_t src[8] = {1, 2, 3, 4, 5, 6, 7, 8}, dst[8];
static uint32_t core1_stack[64];

void irq0_handler(void)                     /* TIMER_IRQ_0 */
{
    REG(TIMER + 0x34) = 1;                  /* INTR: clear alarm 0 */
    alarms++;
}

static void unreset(uint32_t bits)
{
    CLR(RESETS) = bits;
    while((REG(RESETS + 8) & bits) != bits)
        ;
}

static void core1_main(void)
{
    core1_word = 0xC0DE0001;
    for(;;)
        __asm volatile("wfi");
}

static uint32_t fifo_pop(void)
{
    while(!(REG(SIO + 0x50) & 1))
        ;
    return REG(SIO + 0x58);
}

static void launch_core1(void (*entry)(void))
{
    uint32_t cmds[6] = {0, 0, 1, 0x10000100, (uint32_t)&core1_stack[64], (uint32_t)entry};
    for(int i = 0; i < 6;) {
        if(!cmds[i]) {
            while(REG(SIO + 0x50) & 1)
                (void)REG(SIO + 0x58);
            __asm volatile("sev");
        }
        REG(SIO + 0x54) = cmds[i];
        __asm volatile("sev");
        i = fifo_pop() == cmds[i] ? i + 1 : 0;
    }
}

int main(void)
{
    /* 1: divider */
    REG(SIO + 0x60) = 1000; REG(SIO + 0x64) = 7;
    r[1] = REG(SIO + 0x70) << 16 | REG(SIO + 0x74);             /* 142, 6: 0x008E0006 */
    REG(SIO + 0x68) = (uint32_t)-1000; REG(SIO + 0x6C) = 7;
    r[2] = REG(SIO + 0x70) + REG(SIO + 0x74);                   /* -142 + -6 = -148: 0xFFFFFF6C */
    r[0] = 1;

    /* 2: spinlock 5 */
    uint32_t a = REG(SIO + 0x114), b = REG(SIO + 0x114);
    REG(SIO + 0x114) = 0;
    r[3] = (a != 0) << 1 | (b == 0);                            /* 3 */
    r[0] = 2;

    /* 3: interpolator 0, lane 0: (ACCUM0 >> 2) & 0xFF + BASE0 */
    REG(SIO + 0xAC) = 2 | 0 << 5 | 7 << 10;                     /* SHIFT 2, MASK_LSB 0, MASK_MSB 7 */
    REG(SIO + 0x80) = 0x1234;
    REG(SIO + 0x88) = 0x100;
    r[4] = REG(SIO + 0xA0);                                     /* 0x18D */
    r[0] = 3;

    /* 4: GPIO25 as SIO output */
    unreset(1u << 5 | 1u << 8);                                 /* IO_BANK0, PADS_BANK0 */
    REG(IO_BANK0 + 25 * 8 + 4) = 5;                             /* FUNCSEL SIO */
    REG(SIO + 0x24) = 1u << 25;
    REG(SIO + 0x14) = 1u << 25;
    r[5] = (REG(SIO + 0x04) >> 25) & 1;                         /* 1 */
    r[0] = 4;

    /* 5: timer alarm 0 in 100 us, three times */
    unreset(1u << 21);
    REG(TIMER + 0x38) = 1;                                      /* INTE alarm 0 */
    NVIC_ISER = 1;
    for(int i = 0; i < 3; i++) {
        REG(TIMER + 0x10) = REG(TIMER + 0x28) + 100;
        while(alarms == (uint32_t)i)
            __asm volatile("wfi");
    }
    r[6] = alarms;                                              /* 3 */
    r[0] = 5;

    /* 6: DMA channel 0 copies 8 words (TREQ permanent) */
    unreset(1u << 2);
    REG(DMA + 0x00) = (uint32_t)src;
    REG(DMA + 0x04) = (uint32_t)dst;
    REG(DMA + 0x08) = 8;
    REG(DMA + 0x0C) = 1 | 2 << 2 | 1 << 4 | 1 << 5 | 0x3F << 15;    /* EN, word, incr both, TREQ force */
    while(REG(DMA + 0x0C) & (1u << 24))
        ;
    uint32_t sum = 0;
    for(int i = 0; i < 8; i++)
        sum += dst[i];
    r[7] = sum;                                                 /* 36 */
    r[0] = 6;

    /* 7: PIO0 SM0: pull block; mov isr, ~osr; push block */
    unreset(1u << 10);
    REG(PIO0 + 0x48) = 0x80A0;
    REG(PIO0 + 0x4C) = 0xA0CF;
    REG(PIO0 + 0x50) = 0x8020;
    REG(PIO0 + 0xCC) = 2u << 12 | 0u << 7;                      /* EXECCTRL: wrap 0..2 */
    REG(PIO0 + 0x00) = 1;                                       /* enable SM0 */
    REG(PIO0 + 0x10) = 0x0F0F0F0F;
    while(REG(PIO0 + 0x04) & (1u << 8))                         /* RXEMPTY0 */
        ;
    r[8] = REG(PIO0 + 0x20);                                    /* 0xF0F0F0F0 */
    r[0] = 7;

    /* 8: ADC input 0, one conversion */
    unreset(1u << 0);
    REG(ADC) = 1;                                               /* EN */
    while(!(REG(ADC) & 0x100))
        ;
    REG(ADC) = 1 | 4 | 0 << 12;                                 /* START_ONCE, AINSEL 0 */
    while(!(REG(ADC) & 0x100))
        ;
    r[9] = REG(ADC + 4);                                        /* 1.65 V of 3.3 V: 0x800 */
    r[0] = 8;

    /* 9: UART0 at 115200 (clk_peri 125 MHz is not running here: the model does not time the line) */
    unreset(1u << 22);
    REG(UART0 + 0x24) = 67; REG(UART0 + 0x28) = 52;
    REG(UART0 + 0x2C) = 0x70;                                   /* 8N1, FIFO */
    REG(UART0 + 0x30) = 0x301;                                  /* UARTEN, TXE, RXE */
    for(const char *s = "RP2040 OK\n"; *s; s++) {
        while(REG(UART0 + 0x18) & 0x20)
            ;
        REG(UART0) = *s;
    }
    r[0] = 9;

    /* 10: core 1 through the boot ROM's launch protocol (its first word, a 0, is drained by the protocol) */
    launch_core1(core1_main);
    while(core1_word != 0xC0DE0001)
        ;
    r[10] = core1_word;
    r[0] = 10;
    for(;;)
        __asm volatile("wfi");
}
