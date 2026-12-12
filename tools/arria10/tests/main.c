// Register-level test of the Arria 10 HPS models, run bare-metal from OCRAM on CPU0.
// Prints one PASS/FAIL line per check on UART1 and ends with "DONE all passed" or "DONE <n> failed".
//
//   global timer   the time reference (300 MHz)
//   osc1timer0     DesignWare APB timer, 1 ms period at 100 MHz, 20 interrupts through the GIC (SPI 117)
//   private timer  Cortex-A9 TWD, 1 ms period at 300 MHz, 20 interrupts (PPI 29)
//   spi1 / A10SR   the dev kit's system resource chip: version, LED register write and read back
//   i2c1 / AT24    EEPROM write and read back at 0x51; an address nobody answers (0x50) aborts with NOACK
//   gpio1          output register reads back through the external port
//   FPGA fabric    only when a design is loaded at 0xFF200000: ID, scratch,
//                  DSP product, M20K RAM and 5 timer interrupts through SPI 19 (a10-baremetal-fabric.resc)
#include <stdint.h>

#define REG(a) (*(volatile uint32_t *)(a))

#define UART1 0xFFC02100u
#define GICD 0xFFFFD000u
#define GICC 0xFFFFC100u
#define GTIMER 0xFFFFC200u
#define TWD 0xFFFFC600u
#define OSC1TIMER0 0xFFD00000u
#define SPI1 0xFFDA5000u
#define I2C1 0xFFC02300u
#define GPIO1 0xFFC02A00u
#define FABRIC 0xFF200000u

#define GT_HZ 300000000u
#define ID_TWD 29u
#define ID_OSC1TIMER0 (32u + 117u)
#define ID_FABRIC (32u + 19u)

static volatile unsigned dw_count, twd_count, fabric_count, spurious;
static unsigned failures;

static void putc_(char c)
{
    while(!(REG(UART1 + 0x14) & 0x20)) { }
    REG(UART1) = (uint8_t)c;
}

static void puts_(const char *s)
{
    while(*s) {
        if(*s == '\n') putc_('\r');
        putc_(*s++);
    }
}

static void putu(unsigned v)
{
    char b[11];
    int i = 0;
    do { b[i++] = '0' + v % 10; v /= 10; } while(v);
    while(i) putc_(b[--i]);
}

static void result(const char *name, int ok, const char *detail, uint32_t value)
{
    puts_(ok ? "PASS " : "FAIL ");
    puts_(name);
    if(detail) { puts_(" "); puts_(detail); puts_(" "); putu(value); }
    puts_("\n");
    if(!ok) failures++;
}

static uint64_t now(void)
{
    uint32_t hi, lo;
    do {
        hi = REG(GTIMER + 0x04);
        lo = REG(GTIMER + 0x00);
    } while(hi != REG(GTIMER + 0x04));
    return ((uint64_t)hi << 32) | lo;
}

static void wait_ms(unsigned ms)
{
    uint64_t end = now() + (uint64_t)ms * (GT_HZ / 1000u);
    while(now() < end) { }
}

static void gic_enable(unsigned id)
{
    REG(GICD + 0x400 + (id & ~3u)) |= 0xA0u << (8 * (id & 3));   // priority
    if(id >= 32) REG(GICD + 0x800 + (id & ~3u)) |= 1u << (8 * (id & 3)); // target CPU0
    REG(GICD + 0x100 + 4 * (id / 32)) = 1u << (id % 32);
}

void irq_handler(void)
{
    uint32_t iar = REG(GICC + 0x0C);
    uint32_t id = iar & 0x3FF;
    if(id == ID_OSC1TIMER0) {
        (void)REG(OSC1TIMER0 + 0x0C);          // EOI
        dw_count++;
    } else if(id == ID_TWD) {
        REG(TWD + 0x0C) = 1;
        twd_count++;
    } else if(id == ID_FABRIC) {
        REG(FABRIC + 0x20) = 1;                // clear the fabric timer flag
        fabric_count++;
    } else if(id < 1020) {
        spurious++;
    }
    if(id < 1020) REG(GICC + 0x10) = iar;
}

// counts interrupts for `ms` and checks the count and the time per interrupt
static void check_periodic(const char *name, volatile unsigned *counter, unsigned expected, unsigned ms)
{
    uint64_t start = now();
    *counter = 0;
    while(*counter < expected && now() - start < (uint64_t)(ms * 3) * (GT_HZ / 1000u)) { }
    uint64_t elapsed = now() - start;
    unsigned us = (unsigned)(elapsed / (GT_HZ / 1000000u));
    int ok = *counter == expected && us >= ms * 1000u * 95 / 100 && us <= ms * 1000u * 105 / 100;
    result(name, ok, "us for the interrupts:", us);
}

// one SPI transfer of `n` bytes to chip select 0; the received bytes replace the sent ones
static int spi_transfer(uint8_t *buf, int n)
{
    REG(SPI1 + 0x08) = 0;                      // SSIENR off
    REG(SPI1 + 0x00) = 0x07;                   // 8-bit frames, transmit and receive
    REG(SPI1 + 0x14) = 4;                      // BAUDR
    REG(SPI1 + 0x10) = 0;                      // SER: no slave while filling
    REG(SPI1 + 0x08) = 1;
    for(int i = 0; i < n; i++) REG(SPI1 + 0x60) = buf[i];
    REG(SPI1 + 0x10) = 1;                      // select CS0: the transfer starts
    for(int i = 0; i < n; i++) {
        unsigned spin = 0;
        while(REG(SPI1 + 0x24) == 0) {         // RXFLR
            if(++spin > 1000000) return 0;
        }
        buf[i] = (uint8_t)REG(SPI1 + 0x60);
    }
    REG(SPI1 + 0x10) = 0;
    return 1;
}

static int a10sr_read(uint8_t reg, uint8_t *value)
{
    uint8_t b[2] = { (uint8_t)(reg | 1), 0 };
    if(!spi_transfer(b, 2)) return 0;
    *value = b[1];
    return 1;
}

static int a10sr_write(uint8_t reg, uint8_t value)
{
    uint8_t b[2] = { reg, value };
    return spi_transfer(b, 2);
}

static void i2c_setup(uint8_t address)
{
    REG(I2C1 + 0x6C) = 0;                      // IC_ENABLE off
    REG(I2C1 + 0x00) = 0x65;                   // master, fast mode, restart enabled, slave off
    REG(I2C1 + 0x04) = address;                // IC_TAR
    REG(I2C1 + 0x30) = 0;                      // mask all
    REG(I2C1 + 0x6C) = 1;
    (void)REG(I2C1 + 0x40);                    // clear all
}

static int i2c_wait_stop(void)
{
    unsigned spin = 0;
    while(!(REG(I2C1 + 0x34) & (1u << 9))) {   // RAW_INTR_STAT.STOP_DET
        if(++spin > 1000000) return 0;
    }
    return 1;
}

static void test_eeprom(void)
{
    i2c_setup(0x51);
    REG(I2C1 + 0x10) = 0x00;                   // address 0x0010
    REG(I2C1 + 0x10) = 0x10;
    REG(I2C1 + 0x10) = 0x5A;
    REG(I2C1 + 0x10) = 0xA5 | (1u << 9);       // STOP
    int ok = i2c_wait_stop();
    (void)REG(I2C1 + 0x40);
    REG(I2C1 + 0x10) = 0x00;
    REG(I2C1 + 0x10) = 0x10;
    REG(I2C1 + 0x10) = (1u << 8) | (1u << 10); // read with RESTART
    REG(I2C1 + 0x10) = (1u << 8) | (1u << 9);  // read with STOP
    ok = ok && i2c_wait_stop();
    unsigned spin = 0;
    while(REG(I2C1 + 0x78) < 2 && ++spin < 1000000) { }   // RXFLR
    uint32_t a = REG(I2C1 + 0x10) & 0xFF, b = REG(I2C1 + 0x10) & 0xFF;
    result("i2c1 at24 write/read", ok && a == 0x5A && b == 0xA5, "bytes:", (a << 8) | b);

    i2c_setup(0x50);
    REG(I2C1 + 0x10) = 0x00 | (1u << 9);
    spin = 0;
    while(!(REG(I2C1 + 0x34) & (1u << 6)) && ++spin < 1000000) { }  // TX_ABRT
    uint32_t source = REG(I2C1 + 0x80);
    (void)REG(I2C1 + 0x54);                    // CLR_TX_ABRT
    result("i2c1 absent device nack", (source & 1) && !(REG(I2C1 + 0x34) & (1u << 6)), "abort source:", source);
    REG(I2C1 + 0x6C) = 0;
}

static void test_fabric(void)
{
    if(REG(FABRIC) != 0xA10C0DE1u) {
        puts_("SKIP fabric (no design at 0xFF200000)\n");
        return;
    }
    result("fabric id", 1, 0, 0);
    REG(FABRIC + 0x04) = 0x12345678u;
    *(volatile uint8_t *)(FABRIC + 0x05) = 0xAB;
    result("fabric scratch byte enables", REG(FABRIC + 0x04) == 0x1234AB78u, "value:", REG(FABRIC + 0x04));
    REG(FABRIC + 0x08) = 0x1FFFF;              // 131071
    REG(FABRIC + 0x0C) = 0x3FFFE;              // -2 in 18 bits
    (void)REG(FABRIC + 0x18);                  // one more cycle for the registered product
    result("fabric dsp product", REG(FABRIC + 0x10) == 0xFFFC0002u && REG(FABRIC + 0x14) == 0xFFFFFFFFu,
           "low word:", REG(FABRIC + 0x10));
    for(unsigned i = 0; i < 1024; i += 97) REG(FABRIC + 0x1000 + 4 * i) = 0xC0DE0000u | i;
    int ram = 1;
    for(unsigned i = 0; i < 1024; i += 97) ram &= REG(FABRIC + 0x1000 + 4 * i) == (0xC0DE0000u | i);
    result("fabric m20k ram", ram, 0, 0);
    gic_enable(ID_FABRIC);
    REG(FABRIC + 0x24) = 1;                    // interrupt enable
    REG(FABRIC + 0x1C) = 100000;               // 1 ms at a 100 MHz fabric clock
    check_periodic("fabric timer irq (5 x 1 ms)", &fabric_count, 5, 5);
    REG(FABRIC + 0x1C) = 0;
    REG(FABRIC + 0x24) = 0;
}

int main(void)
{
    puts_("arria10 hps test\n");
    REG(GTIMER + 0x08) = 1;                    // global timer on, no prescaler

    REG(GICD + 0x000) = 1;
    REG(GICC + 0x004) = 0xF0;                  // priority mask
    REG(GICC + 0x000) = 1;
    __asm__ volatile("cpsie i");

    uint64_t t0 = now();
    wait_ms(1);
    result("global timer runs", now() - t0 >= GT_HZ / 1000u, 0, 0);

    gic_enable(ID_OSC1TIMER0);
    REG(OSC1TIMER0 + 0x00) = 100000;           // 1 ms at 100 MHz
    REG(OSC1TIMER0 + 0x08) = 0x3;              // enable, user-defined (periodic) mode, interrupt unmasked
    check_periodic("osc1timer0 irq (20 x 1 ms)", &dw_count, 20, 20);
    REG(OSC1TIMER0 + 0x08) = 0;

    gic_enable(ID_TWD);
    REG(TWD + 0x00) = GT_HZ / 1000u;
    REG(TWD + 0x08) = 0x7;                     // enable, auto-reload, interrupt
    check_periodic("private timer irq (20 x 1 ms)", &twd_count, 20, 20);
    REG(TWD + 0x08) = 0;

    uint8_t version = 0, leds = 0;
    int ok = a10sr_read(0x00, &version);
    result("spi1 a10sr version", ok && version != 0, "version:", version);
    ok = a10sr_write(0x02, 0xA0) && a10sr_read(0x02, &leds);
    result("spi1 a10sr leds", ok && leds == 0xA0, "register:", leds);

    test_eeprom();

    REG(GPIO1 + 0x04) = 0x00F000;              // bits 15:12 outputs
    REG(GPIO1 + 0x00) = 0x00A000;
    result("gpio1 output readback", (REG(GPIO1 + 0x50) & 0x00F000) == 0x00A000, "ext_porta:", REG(GPIO1 + 0x50));

    test_fabric();

    result("no spurious interrupts", spurious == 0, "count:", spurious);
    if(failures == 0) {
        puts_("DONE all passed\n");
    } else {
        puts_("DONE ");
        putu(failures);
        puts_(" failed\n");
    }
    for(;;) __asm__ volatile("wfi");
}
