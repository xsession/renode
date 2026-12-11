/* MPC5200B bare-metal register test: PSC3 UART, time base, decrementer, GPT timers through
 * the interrupt controller, PSC receive interrupt, I2C and BestComm interrupt registers.
 * Prints one "PASS <name>" or "FAIL <name> ..." line per check and "DONE" at the end. */
#include <stdint.h>

#define MBAR 0xF0000000u
#define REG32(a) (*(volatile uint32_t *)(a))
#define REG16(a) (*(volatile uint16_t *)(a))
#define REG8(a)  (*(volatile uint8_t *)(a))

#define PIC        (MBAR + 0x500)
#define PIC_PER_MASK  REG32(PIC + 0x00)
#define PIC_CTRL      REG32(PIC + 0x10)
#define PIC_MAIN_MASK REG32(PIC + 0x14)
#define PIC_ENC       REG32(PIC + 0x24)
#define GPT(n)     (MBAR + 0x600 + (n) * 0x10)
#define PSC3       (MBAR + 0x2400)
#define I2C2       (MBAR + 0x3D40)
#define SDMA       (MBAR + 0x1200)
#define IPB_HZ     133333333u
#define TB_HZ      33333333u

static volatile unsigned dec_ticks, gpt_ticks, rx_count;
static volatile char rx_last;
static int failures;

static inline uint32_t tbl(void) { uint32_t v; __asm__ volatile("mftb %0" : "=r"(v)); return v; }
static inline void set_dec(uint32_t v) { __asm__ volatile("mtdec %0" :: "r"(v)); }
static inline uint32_t get_msr(void) { uint32_t v; __asm__ volatile("mfmsr %0" : "=r"(v)); return v; }
static inline void set_msr(uint32_t v) { __asm__ volatile("mtmsr %0; isync" :: "r"(v)); }

static void putc_(char c)
{
    while (!(REG16(PSC3 + 0x04) & 0x0400))
        ;
    REG8(PSC3 + 0x0C) = c;
}

static void puts_(const char *s)
{
    while (*s) {
        if (*s == '\n')
            putc_('\r');
        putc_(*s++);
    }
}

static void putu(uint32_t v)
{
    char b[12];
    int i = 0;
    do { b[i++] = '0' + v % 10; v /= 10; } while (v);
    while (i) putc_(b[--i]);
}

static void check(const char *name, int ok, uint32_t value)
{
    puts_(ok ? "PASS " : "FAIL ");
    puts_(name);
    puts_(" ");
    putu(value);
    puts_("\n");
    if (!ok)
        failures++;
}

static void uart_init(void)
{
    REG8(PSC3 + 0x08) = 0x0A;           /* disable rx/tx */
    REG8(PSC3 + 0x08) = 0x20;           /* reset receiver */
    REG8(PSC3 + 0x08) = 0x30;           /* reset transmitter */
    REG8(PSC3 + 0x08) = 0x10;           /* reset mode pointer */
    REG8(PSC3 + 0x00) = 0x13;           /* MR1: 8 bits, no parity */
    REG8(PSC3 + 0x00) = 0x07;           /* MR2: one stop bit */
    REG16(PSC3 + 0x04) = 0xDD00;        /* /32 prescaler */
    REG8(PSC3 + 0x18) = 0;              /* divider for 115200 baud */
    REG8(PSC3 + 0x1C) = 36;
    REG8(PSC3 + 0x08) = 0x05;           /* enable rx and tx */
}

void exception(int kind)
{
    if (kind == 9) {
        dec_ticks++;
        set_dec(TB_HZ / 1000);
        return;
    }
    uint32_t enc = PIC_ENC;
    if (enc & 0x00200000) {             /* main interrupt */
        int irq = (enc >> 16) & 0x1F;
        if (irq == 11) {                /* GPT2 */
            gpt_ticks++;
            REG32(GPT(2) + 0x0C) = 0x0F;
        }
    } else if (enc & 0x20000000) {      /* peripheral interrupt */
        int irq = (enc >> 24) & 0x1F;
        if (irq == 3) {                 /* PSC3 */
            while (REG16(PSC3 + 0x04) & 0x0100) {
                rx_last = REG8(PSC3 + 0x0C);
                rx_count++;
            }
        }
    }
}

static void wait_tb(uint32_t ticks)
{
    uint32_t start = tbl();
    while (tbl() - start < ticks)
        ;
}

int main(void)
{
    uart_init();
    puts_("\nMPC5200B bare-metal test\n");

    /* time base advances with virtual time */
    uint32_t a = tbl();
    wait_tb(1000);
    check("timebase", tbl() - a >= 1000, tbl() - a);

    /* GPT1 one-shot of 1 ms measured with the time base: expect ~33333 ticks */
    REG32(GPT(1) + 0x0C) = 0x0F;
    REG32(GPT(1) + 0x04) = (3u << 16) | (IPB_HZ / 3000u);   /* prescaler 3: 1 ms */
    uint32_t t0 = tbl();
    REG32(GPT(1) + 0x00) = 0x1004;                /* GPIO mode + counter enable */
    while (!(REG32(GPT(1) + 0x0C) & 1))
        ;
    uint32_t dt = tbl() - t0;
    check("gpt_oneshot_1ms_tb_ticks", dt > 31000 && dt < 36000, dt);
    REG32(GPT(1) + 0x00) = 0;

    /* interrupt controller: route critical normally, master external enable, mask all */
    PIC_PER_MASK = 0xFFFFFFFF;
    PIC_MAIN_MASK = 0x0001FFFF;
    PIC_CTRL = 0x00001001;
    check("pic_mask_readback", PIC_MAIN_MASK == 0x0001FFFF, PIC_MAIN_MASK);

    /* decrementer: 1 ms period for 20 ms */
    set_dec(TB_HZ / 1000);
    set_msr(get_msr() | 0x8000);                  /* MSR[EE] */
    wait_tb(TB_HZ / 50);
    set_msr(get_msr() & ~0x8000);
    check("decrementer_irqs_in_20ms", dec_ticks >= 18 && dec_ticks <= 22, dec_ticks);
    set_dec(0x7FFFFFFF);

    /* GPT2 continuous 1 kHz interrupt through the PIC (main 11) for 20 ms */
    REG32(GPT(2) + 0x04) = (3u << 16) | (IPB_HZ / 3000u);
    REG32(GPT(2) + 0x00) = 0x1504;                /* continuous, IRQ enable, counter enable */
    PIC_MAIN_MASK &= ~(1u << (16 - 11));
    set_msr(get_msr() | 0x8000);
    wait_tb(TB_HZ / 50);
    set_msr(get_msr() & ~0x8000);
    REG32(GPT(2) + 0x00) = 0;
    check("gpt2_irqs_in_20ms", gpt_ticks >= 18 && gpt_ticks <= 22, gpt_ticks);

    /* BestComm interrupt registers: IntMask reads back, IntPend is write-1-to-clear */
    REG32(SDMA + 0x18) = 0xFFFF0000;
    check("bestcomm_intmask", REG32(SDMA + 0x18) == 0xFFFF0000, REG32(SDMA + 0x18));
    REG32(SDMA + 0x14) = 0xFFFFFFFF;
    check("bestcomm_intpend_clear", REG32(SDMA + 0x14) == 0, REG32(SDMA + 0x14));

    /* I2C2: address an absent device and expect no acknowledge */
    REG8(I2C2 + 0x08) = 0x80;                     /* enable */
    REG8(I2C2 + 0x0C) = 0;
    REG8(I2C2 + 0x08) = 0xB0;                     /* master, transmit */
    REG8(I2C2 + 0x10) = 0x7E << 1;
    while (!(REG8(I2C2 + 0x0C) & 0x02))
        ;
    check("i2c_nak_absent_device", REG8(I2C2 + 0x0C) & 0x01, REG8(I2C2 + 0x0C));
    REG8(I2C2 + 0x08) = 0x80;

    /* PSC3 receive interrupt (peripheral 3): the test sends "x" */
    REG16(PSC3 + 0x14) = 0x0200;                  /* RxRDY interrupt */
    PIC_PER_MASK &= ~(1u << (31 - 3));
    set_msr(get_msr() | 0x8000);
    puts_("SEND A CHARACTER\n");
    while (rx_count == 0)
        ;
    check("psc3_rx_irq", rx_last == 'x', rx_last);

    puts_(failures ? "DONE with failures\n" : "DONE all passed\n");
    for (;;)
        ;
}
