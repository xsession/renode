/*
 * Register-level check of the Renode ESP8266 models (bare metal, no SDK): UART0, GPIO with an edge
 * interrupt (GPIO2 wired to GPIO4 by periph.resc), FRC1 interrupts, CCOMPARE0, CCOUNT against FRC2,
 * SPI flash erase/program/read through the SPI0 flash controller and the cache window, RTC scratch and
 * the eFuse MAC. Results land in r[] (see periph.resc), and UART0 prints "ESP8266 OK" when all pass.
 * Copyright (c) 2026 embeddyn contributors. MIT License.
 */
#include <stdint.h>

#define REG(a) (*(volatile uint32_t *)(a))
#define UART0_FIFO   REG(0x60000000)
#define GPIO_OUT_W1TS REG(0x60000304)
#define GPIO_OUT_W1TC REG(0x60000308)
#define GPIO_EN_W1TS REG(0x60000310)
#define GPIO_IN      REG(0x60000318)
#define GPIO_STATUS  REG(0x6000031C)
#define GPIO_STATUS_W1TC REG(0x60000324)
#define GPIO_PIN(n)  REG(0x60000328 + 4 * (n))
#define FRC1_LOAD    REG(0x60000600)
#define FRC1_CTRL    REG(0x60000608)
#define FRC1_INT     REG(0x6000060C)
#define FRC2_LOAD    REG(0x60000620)
#define FRC2_COUNT   REG(0x60000624)
#define FRC2_CTRL    REG(0x60000628)
#define DPORT_EDGE   REG(0x3FF00004)
#define EFUSE(n)     REG(0x3FF00050 + 4 * (n))
#define RTC_STORE0   REG(0x60000730)
#define SPI0_CMD     REG(0x60000200)
#define SPI0_ADDR    REG(0x60000204)
#define SPI0_W(n)    REG(0x60000240 + 4 * (n))

volatile uint32_t r[12];
static volatile uint32_t gpio_irqs, frc1_irqs, ccmp_irqs;

static inline uint32_t ccount(void)
{
    uint32_t c;
    __asm__ volatile("rsr %0, ccount" : "=a"(c));
    return c;
}

static void puts0(const char *s)
{
    while(*s) {
        UART0_FIFO = (uint8_t)*s++;
    }
}

void isr(uint32_t cause)
{
    uint32_t pending;
    if(cause != 4) {            /* not a level-1 interrupt: stop */
        for(;;) {
        }
    }
    __asm__ volatile("rsr %0, interrupt" : "=a"(pending));
    if(pending & (1 << 4)) {
        gpio_irqs++;
        GPIO_STATUS_W1TC = GPIO_STATUS;
    }
    if(pending & (1 << 9)) {
        frc1_irqs++;
        FRC1_INT = 1;
        __asm__ volatile("wsr %0, intclear" : : "a"(1 << 9));
    }
    if(pending & (1 << 6)) {
        ccmp_irqs++;
        uint32_t far = ccount() - 1;     /* disarm: next match a full wrap away */
        __asm__ volatile("wsr %0, ccompare0" : : "a"(far));
    }
}

static void flash_cmd(uint32_t cmd, uint32_t addr)
{
    SPI0_ADDR = addr;
    SPI0_CMD = cmd;
    while(SPI0_CMD) {
    }
}

int main(void)
{
    uint32_t ok = 1;
    r[0] = 0x8266;

    /* GPIO: GPIO2 output, GPIO4 input with a rising-edge interrupt (pin type 1) */
    GPIO_EN_W1TS = 1 << 2;
    GPIO_PIN(4) = 1 << 7;
    GPIO_STATUS_W1TC = 0xFFFF;
    __asm__ volatile("wsr %0, intenable" : : "a"((1 << 4) | (1 << 9) | (1 << 6)));
    for(int i = 0; i < 3; i++) {
        GPIO_OUT_W1TS = 1 << 2;
        GPIO_OUT_W1TC = 1 << 2;
    }
    for(volatile int i = 0; i < 1000; i++) {
    }
    r[1] = gpio_irqs;                       /* 1: the status bit stays set until cleared, so the edges coalesce */
    GPIO_OUT_W1TS = 1 << 2;
    r[2] = (GPIO_IN >> 4) & 1;              /* the wire carries the level: 1 */

    /* FRC1: 100 us at 80 MHz, auto-reload, edge interrupt */
    DPORT_EDGE |= 2;
    FRC1_LOAD = 8000;
    FRC1_CTRL = (1 << 7) | (1 << 6);
    /* FRC2 at 80 MHz / 16 for the CCOUNT rate */
    FRC2_CTRL = (1 << 7) | (1 << 2);
    FRC2_LOAD = 0;
    uint32_t c0 = ccount(), f0 = FRC2_COUNT;
    while(frc1_irqs < 5) {
    }
    uint32_t c1 = ccount(), f1 = FRC2_COUNT;
    FRC1_CTRL = 0;
    r[3] = frc1_irqs;                       /* 5 */
    r[4] = (c1 - c0) / (f1 - f0);           /* 16: CCOUNT at 80 MHz, FRC2 at 5 MHz */

    /* CCOMPARE0 1 ms ahead */
    uint32_t target = ccount() + 80000;
    __asm__ volatile("wsr %0, ccompare0" : : "a"(target));
    while(!ccmp_irqs) {
    }
    r[5] = ccmp_irqs;                       /* 1 */
    r[6] = (ccount() - target) < 8000;      /* fired within 0.1 ms: 1 */

    /* SPI flash: erase the sector at 1 MB, program 8 bytes, read them back by command and through the cache window */
    flash_cmd(1u << 30, 0);                 /* WREN */
    flash_cmd(1u << 24, 0x100000);          /* SE */
    SPI0_W(0) = 0x12345678;
    SPI0_W(1) = 0x9ABCDEF0;
    flash_cmd(1u << 30, 0);
    flash_cmd(1u << 25, 0x100000 | (8u << 24));     /* PP 8 bytes */
    SPI0_W(0) = SPI0_W(1) = 0;
    flash_cmd(1u << 31, 0x100000 | (8u << 24));     /* READ 8 bytes */
    r[7] = SPI0_W(1);                       /* 0x9ABCDEF0 */
    r[8] = REG(0x40300000) ^ REG(0x40300008);       /* mapped data ^ erased 0xFFFFFFFF = ~0x12345678 */

    /* RTC scratch and eFuse MAC (5C:CF:7F:12:34:56) */
    RTC_STORE0 = 0xC0FFEE;
    r[9] = RTC_STORE0;
    r[10] = EFUSE(0) >> 24;                 /* 0x56: last MAC byte */

    ok = r[1] >= 1 && r[2] == 1 && r[3] == 5 && r[4] == 16 && r[5] == 1 && r[6] == 1 && r[7] == 0x9ABCDEF0
         && r[8] == ~0x12345678u && r[9] == 0xC0FFEE && r[10] == 0x56;
    r[11] = ok;
    puts0(ok ? "ESP8266 OK\n" : "ESP8266 FAIL\n");
    for(;;) {
    }
}
