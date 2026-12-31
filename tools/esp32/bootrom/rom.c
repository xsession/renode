/*
 * Behavioural ESP32 boot ROM for Renode (C part).
 *
 * Boots like the mask ROM: prints the ROM banner, loads the second-stage bootloader image found at flash
 * offset 0x1000 into IRAM/DRAM and enters it; the APP CPU waits until ets_set_appcpu_boot_addr() gives it an
 * entry. It also implements the ROM functions ESP-IDF (and so the Arduino core) link against, at their real
 * addresses (rom_table.S): console output and printf, delays, reset control, the flash MMU/cache helpers,
 * the SPI flash helpers, the GPIO matrix helpers, the analog-I2C register helpers, CRC/MD5 and the C library
 * subset the bootloader uses. Soft-float and integer helpers come from libgcc.
 *
 * Functions whose ROM entry is above 0x40040000 live in .rom_hi.text so the jump in their entry stub reaches.
 * Copyright (c) 2026 embeddyn contributors. MIT License.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#define HI __attribute__((section(".rom_hi.text")))
#define REG(a) (*(volatile uint32_t *)(a))

/* ---- peripheral addresses ---- */
#define DPORT                   0x3ff00000
#define DPORT_PRO_CACHE_CTRL    (DPORT + 0x040)
#define DPORT_APP_CACHE_CTRL    (DPORT + 0x058)
#define DPORT_PERI_CLK_EN       (DPORT + 0x01c)
#define DPORT_PERI_RST_EN       (DPORT + 0x020)
#define DPORT_PRO_INTR_MAP      (DPORT + 0x104)
#define DPORT_APP_INTR_MAP      (DPORT + 0x218)
#define CACHE_ENABLE            (1u << 3)
#define CACHE_FLUSH_ENA         (1u << 4)
#define CACHE_FLUSH_DONE        (1u << 5)
#define MMU_TABLE_PRO           0x3ff10000
#define MMU_TABLE_APP           0x3ff12000
#define MMU_INVALID             0x100
#define UART_BASE(n)            ((n) == 0 ? 0x3ff40000 : (n) == 1 ? 0x3ff50000 : 0x3ff6e000)
#define SPI1                    0x3ff42000
#define SPI0                    0x3ff43000
#define GPIO                    0x3ff44000
#define GPIO_FUNC_IN_SEL(s)     (GPIO + 0x130 + 4 * (s))
#define GPIO_FUNC_OUT_SEL(g)    (GPIO + 0x530 + 4 * (g))
#define RTC_CNTL                0x3ff48000
#define RTC_CNTL_OPTIONS0       (RTC_CNTL + 0x00)
#define RTC_CNTL_RESET_STATE    (RTC_CNTL + 0x34)
#define IO_MUX                  0x3ff49000

#define SPI_CMD     0x00
#define SPI_ADDR    0x04
#define SPI_CTRL    0x08
#define SPI_CLOCK   0x18
#define SPI_USER    0x1c
#define SPI_USER1   0x20
#define SPI_USER2   0x24
#define SPI_MOSI_DLEN 0x28
#define SPI_MISO_DLEN 0x2c
#define SPI_W0      0x80
#define SPI_USR     (1u << 18)
#define USR_COMMAND (1u << 31)
#define USR_ADDR    (1u << 30)
#define USR_MISO    (1u << 28)
#define USR_MOSI    (1u << 27)

/* ---- ROM data the SDK addresses directly (see rom.ld for their placement) ---- */
typedef struct {
    uint32_t device_id, chip_size, block_size, sector_size, page_size, status_mask;
} esp_rom_spiflash_chip_t;
extern esp_rom_spiflash_chip_t g_rom_flashchip;
extern uint8_t g_rom_spiflash_dummy_len_plus[3];
extern void *syscall_table_ptr_pro, *syscall_table_ptr_app;

/* ---- ROM private state (.bss in the ROM's own data area) ---- */
static void (*putc1_fn)(char);
static void (*putc2_fn)(char);
static volatile uint32_t appcpu_boot_addr;
extern uint32_t g_ticks_per_us_pro, g_ticks_per_us_app;
#define ticks_per_us (*cpu_ticks_per_us())
static uint8_t console_uart;
static uint8_t regi2c_regs[8][32];

void rom_jump(uint32_t entry, uint32_t sp);
static uint32_t *cpu_ticks_per_us(void)
{
    uint32_t prid;
    __asm__ volatile("rsr %0, prid" : "=r"(prid));
    return (prid & 0xffff) == 0xabab ? &g_ticks_per_us_app : &g_ticks_per_us_pro;
}
int ets_printf(const char *fmt, ...);

/* ======================================================================================================== */
/* C library subset                                                                                          */
/* ======================================================================================================== */
void *memcpy(void *d, const void *s, size_t n)
{
    uint8_t *dp = d;
    const uint8_t *sp = s;
    if((((uintptr_t)dp | (uintptr_t)sp | n) & 3) == 0) {
        uint32_t *dw = d;
        const uint32_t *sw = s;
        for(size_t i = 0; i < n / 4; i++) {
            dw[i] = sw[i];
        }
        return d;
    }
    while(n--) {
        *dp++ = *sp++;
    }
    return d;
}

void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *dp = d;
    const uint8_t *sp = s;
    if(dp <= sp || dp >= sp + n) {
        return memcpy(d, s, n);
    }
    while(n--) {
        dp[n] = sp[n];
    }
    return d;
}

void *memset(void *d, int c, size_t n)
{
    uint8_t *p = d;
    while(n--) {
        *p++ = (uint8_t)c;
    }
    return d;
}

void bzero(void *d, size_t n)
{
    memset(d, 0, n);
}

int memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    for(; n; n--, x++, y++) {
        if(*x != *y) {
            return *x - *y;
        }
    }
    return 0;
}

void *memchr(const void *s, int c, size_t n)
{
    const uint8_t *p = s;
    for(; n; n--, p++) {
        if(*p == (uint8_t)c) {
            return (void *)p;
        }
    }
    return 0;
}

void *memrchr(const void *s, int c, size_t n)
{
    const uint8_t *p = s;
    while(n--) {
        if(p[n] == (uint8_t)c) {
            return (void *)(p + n);
        }
    }
    return 0;
}

void *memccpy(void *d, const void *s, int c, size_t n)
{
    uint8_t *dp = d;
    const uint8_t *sp = s;
    while(n--) {
        if((*dp++ = *sp++) == (uint8_t)c) {
            return dp;
        }
    }
    return 0;
}

size_t strlen(const char *s)
{
    const char *p = s;
    while(*p) {
        p++;
    }
    return p - s;
}

size_t strnlen(const char *s, size_t n)
{
    size_t i = 0;
    while(i < n && s[i]) {
        i++;
    }
    return i;
}

int strcmp(const char *a, const char *b)
{
    while(*a && *a == *b) {
        a++;
        b++;
    }
    return (uint8_t)*a - (uint8_t)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for(; n; n--, a++, b++) {
        if(*a != *b || !*a) {
            return (uint8_t)*a - (uint8_t)*b;
        }
    }
    return 0;
}

char *strcpy(char *d, const char *s)
{
    char *r = d;
    while((*d++ = *s++)) {
    }
    return r;
}

char *strncpy(char *d, const char *s, size_t n)
{
    char *r = d;
    while(n && *s) {
        *d++ = *s++;
        n--;
    }
    while(n--) {
        *d++ = 0;
    }
    return r;
}

char *strcat(char *d, const char *s)
{
    strcpy(d + strlen(d), s);
    return d;
}

char *strncat(char *d, const char *s, size_t n)
{
    char *p = d + strlen(d);
    while(n-- && *s) {
        *p++ = *s++;
    }
    *p = 0;
    return d;
}

size_t strlcpy(char *d, const char *s, size_t n)
{
    size_t l = strlen(s);
    if(n) {
        size_t c = l < n - 1 ? l : n - 1;
        memcpy(d, s, c);
        d[c] = 0;
    }
    return l;
}

size_t strlcat(char *d, const char *s, size_t n)
{
    size_t dl = strnlen(d, n);
    if(dl == n) {
        return n + strlen(s);
    }
    return dl + strlcpy(d + dl, s, n - dl);
}

char *strchr(const char *s, int c)
{
    for(;; s++) {
        if(*s == (char)c) {
            return (char *)s;
        }
        if(!*s) {
            return 0;
        }
    }
}

char *strrchr(const char *s, int c)
{
    const char *r = 0;
    for(;; s++) {
        if(*s == (char)c) {
            r = s;
        }
        if(!*s) {
            return (char *)r;
        }
    }
}

size_t strspn(const char *s, const char *accept)
{
    size_t n = 0;
    while(s[n] && strchr(accept, s[n])) {
        n++;
    }
    return n;
}

size_t strcspn(const char *s, const char *reject)
{
    size_t n = 0;
    while(s[n] && !strchr(reject, s[n])) {
        n++;
    }
    return n;
}

char *strstr(const char *h, const char *n)
{
    size_t l = strlen(n);
    if(!l) {
        return (char *)h;
    }
    for(; *h; h++) {
        if(!strncmp(h, n, l)) {
            return (char *)h;
        }
    }
    return 0;
}

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

char *strcasestr(const char *h, const char *n)
{
    size_t l = strlen(n);
    for(; *h; h++) {
        size_t i = 0;
        while(i < l && lower((uint8_t)h[i]) == lower((uint8_t)n[i])) {
            i++;
        }
        if(i == l) {
            return (char *)h;
        }
    }
    return l ? 0 : (char *)h;
}

char *strsep(char **sp, const char *delim)
{
    char *s = *sp;
    if(!s) {
        return 0;
    }
    char *e = s + strcspn(s, delim);
    if(*e) {
        *e = 0;
        *sp = e + 1;
    } else {
        *sp = 0;
    }
    return s;
}

int isascii(int c) { return (unsigned)c < 128; }
int toascii(int c) { return c & 0x7f; }
int isblank(int c) { return c == ' ' || c == '\t'; }
int iscntrl(int c) { return (unsigned)c < 32 || c == 127; }
int isprint(int c) { return c >= 32 && c < 127; }
int isgraph(int c) { return c > 32 && c < 127; }
int ispunct(int c)
{
    return isgraph(c) && !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z');
}

void abort(void)
{
    ets_printf("abort() called\n");
    for(;;) {
    }
}

void __dummy_lock(void *l) { (void)l; }
int __dummy_lock_try(void *l) { (void)l; return 0; }
const char *__sccl(char *tab, const char *fmt) { (void)tab; return fmt; }
HI int __submore(void *r, void *fp) { (void)r; (void)fp; return -1; }

HI int __ascii_wctomb(void *r, char *s, int wc, void *state)
{
    (void)r;
    (void)state;
    if(!s) {
        return 0;
    }
    if((unsigned)wc > 255) {
        return -1;
    }
    *s = (char)wc;
    return 1;
}

HI char *__utoa(unsigned value, char *str, int base)
{
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    char tmp[33];
    int i = 0;
    if(base < 2 || base > 36) {
        str[0] = 0;
        return 0;
    }
    do {
        tmp[i++] = digits[value % base];
        value /= base;
    } while(value);
    int j = 0;
    while(i) {
        str[j++] = tmp[--i];
    }
    str[j] = 0;
    return str;
}

HI char *utoa(unsigned value, char *str, int base)
{
    return __utoa(value, str, base);
}

HI char *__itoa(int value, char *str, int base)
{
    if(base == 10 && value < 0) {
        str[0] = '-';
        __utoa((unsigned)-value, str + 1, base);
        return str;
    }
    return __utoa((unsigned)value, str, base);
}

HI char *itoa(int value, char *str, int base)
{
    return __itoa(value, str, base);
}

HI int abs(int v) { return v < 0 ? -v : v; }
HI long labs(long v) { return v < 0 ? -v : v; }
typedef struct { int quot, rem; } div_t;
typedef struct { long quot, rem; } ldiv_t;
HI div_t div(int n, int d) { div_t r = { n / d, n % d }; return r; }
HI ldiv_t ldiv(long n, long d) { ldiv_t r = { n / d, n % d }; return r; }

HI void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))
{
    /* shell sort with a byte-wise swap: no recursion and no extra memory */
    uint8_t *b = base;
    for(size_t gap = n / 2; gap; gap /= 2) {
        for(size_t i = gap; i < n; i++) {
            for(size_t j = i; j >= gap && cmp(b + (j - gap) * size, b + j * size) > 0; j -= gap) {
                uint8_t *x = b + (j - gap) * size, *y = b + j * size;
                for(size_t k = 0; k < size; k++) {
                    uint8_t t = x[k];
                    x[k] = y[k];
                    y[k] = t;
                }
            }
        }
    }
}

/* the ROM's newlib syscall stubs go through the table the application installs */
typedef int (*sys_fn)();
static sys_fn syscall(int index)
{
    uint32_t prid;
    __asm__ volatile("rsr %0, prid" : "=r"(prid));
    void **table = (prid & 0xffff) == 0xabab ? syscall_table_ptr_app : syscall_table_ptr_pro;
    return table ? (sys_fn)table[index] : 0;
}
static void *reent(void)
{
    sys_fn f = syscall(0);
    return f ? (void *)f() : 0;
}
#define SYSCALL(idx, ...) do { sys_fn f = syscall(idx); return f ? f(reent(), ##__VA_ARGS__) : -1; } while(0)
int close(int fd) { SYSCALL(19, fd); }
int open(const char *path, int flags, int mode) { SYSCALL(20, path, flags, mode); }
int write(int fd, const void *buf, int len) { SYSCALL(21, fd, buf, len); }
int read(int fd, void *buf, int len) { SYSCALL(23, fd, buf, len); }
int times(void *buf) { SYSCALL(8, buf); }
void *sbrk(int incr) { sys_fn f = syscall(15); return f ? (void *)f(reent(), incr) : (void *)-1; }

/* ======================================================================================================== */
/* console                                                                                                   */
/* ======================================================================================================== */
void uart_tx_one_char_raw(uint8_t uart, char c)
{
    uint32_t base = UART_BASE(uart);
    while(((REG(base + 0x1c) >> 16) & 0xff) >= 126) {
    }
    REG(base) = (uint8_t)c;
}

void ets_write_char_uart(char c)
{
    if(c == '\n') {
        uart_tx_one_char_raw(console_uart, '\r');
    }
    uart_tx_one_char_raw(console_uart, c);
}

int uart_tx_one_char(uint8_t c)
{
    uart_tx_one_char_raw(console_uart, (char)c);
    return 0;
}

int uart_rx_one_char(uint8_t *c)
{
    uint32_t base = UART_BASE(console_uart);
    if(!(REG(base + 0x1c) & 0xff)) {
        return 1;
    }
    *c = (uint8_t)REG(base);
    return 0;
}

void ets_install_putc1(void (*f)(char)) { putc1_fn = f; }
void ets_install_putc2(void (*f)(char)) { putc2_fn = f; }
void ets_install_uart_printf(void) { putc1_fn = ets_write_char_uart; }
void uart_tx_switch(uint8_t uart) { console_uart = uart; }

void uart_tx_flush(uint8_t uart)
{
    uint32_t base = UART_BASE(uart);
    while((REG(base + 0x1c) >> 16) & 0xff) {
    }
}

static void out(char c)
{
    if(putc1_fn) {
        putc1_fn(c);
    }
    if(putc2_fn) {
        putc2_fn(c);
    }
}

static void put_num(unsigned long long v, unsigned base, int upper, int width, char pad, int left, int neg)
{
    char buf[24];
    int n = 0;
    do {
        unsigned d = v % base;
        buf[n++] = d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10;
        v /= base;
    } while(v);
    int len = n + (neg ? 1 : 0);
    if(neg && pad == '0') {
        out('-');
    }
    if(!left) {
        for(; width > len; width--) {
            out(pad);
        }
    }
    if(neg && pad != '0') {
        out('-');
    }
    while(n) {
        out(buf[--n]);
    }
    for(; width > len; width--) {
        out(' ');
    }
}

static void vprint(const char *fmt, va_list ap)
{
    for(; *fmt; fmt++) {
        if(*fmt != '%') {
            out(*fmt);
            continue;
        }
        fmt++;
        int left = 0, width = 0, lng = 0;
        char pad = ' ';
        if(*fmt == '-') {
            left = 1;
            fmt++;
        }
        if(*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while(*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt++ - '0');
        }
        if(*fmt == '.') {
            fmt++;
            while(*fmt >= '0' && *fmt <= '9') {
                fmt++;
            }
        }
        while(*fmt == 'l' || *fmt == 'h' || *fmt == 'z') {
            if(*fmt == 'l') {
                lng++;
            }
            fmt++;
        }
        switch(*fmt) {
        case 'd':
        case 'i': {
            long long v = lng > 1 ? va_arg(ap, long long) : va_arg(ap, int);
            put_num(v < 0 ? -v : v, 10, 0, width, pad, left, v < 0);
            break;
        }
        case 'u':
            put_num(lng > 1 ? va_arg(ap, unsigned long long) : va_arg(ap, unsigned), 10, 0, width, pad, left, 0);
            break;
        case 'x':
        case 'X':
            put_num(lng > 1 ? va_arg(ap, unsigned long long) : va_arg(ap, unsigned), 16, *fmt == 'X', width, pad,
                    left, 0);
            break;
        case 'p':
            out('0');
            out('x');
            put_num(va_arg(ap, unsigned), 16, 0, 8, '0', 0, 0);
            break;
        case 'c':
            out((char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if(!s) {
                s = "(null)";
            }
            int l = strlen(s);
            if(!left) {
                for(; width > l; width--) {
                    out(' ');
                }
            }
            while(*s) {
                out(*s++);
            }
            for(; width > l; width--) {
                out(' ');
            }
            break;
        }
        case '%':
            out('%');
            break;
        case 0:
            return;
        default:
            out('%');
            out(*fmt);
        }
    }
}

int ets_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprint(fmt, ap);
    va_end(ap);
    return 0;
}

/* ======================================================================================================== */
/* clocks, delays, reset                                                                                     */
/* ======================================================================================================== */
static uint32_t ccount(void)
{
    uint32_t c;
    __asm__ volatile("rsr %0, ccount" : "=r"(c));
    return c;
}

void ets_delay_us(uint32_t us)
{
    uint32_t start = ccount();
    uint32_t ticks = us * ticks_per_us;
    while(ccount() - start < ticks) {
        /* spin a little between CCOUNT reads: each read is an exit from translated code in the emulator */
        uint32_t n = ticks_per_us;
        __asm__ volatile("loopnez %0, 1f\n nop\n 1:" : "+r"(n));
    }
}

void ets_update_cpu_frequency_rom(uint32_t mhz) { ticks_per_us = mhz; }
uint32_t ets_get_cpu_frequency(void) { return ticks_per_us; }
uint32_t ets_get_detected_xtal_freq(void) { return 40000000; }
uint32_t ets_efuse_get_spiconfig(void) { return 0; }

uint32_t rtc_get_reset_reason(int cpu)
{
    return (REG(RTC_CNTL_RESET_STATE) >> (cpu ? 6 : 0)) & 0x3f;
}

void software_reset(void)
{
    REG(RTC_CNTL_OPTIONS0) |= 1u << 31;
    for(;;) {
    }
}

void software_reset_cpu(int cpu)
{
    REG(RTC_CNTL_OPTIONS0) |= cpu ? (1u << 4) : (1u << 5);
}

void set_rtc_memory_crc(void) { }

void ets_set_appcpu_boot_addr(uint32_t addr) { appcpu_boot_addr = addr; }

void intr_matrix_set(int cpu, uint32_t source, uint32_t intr)
{
    REG((cpu ? DPORT_APP_INTR_MAP : DPORT_PRO_INTR_MAP) + 4 * source) = intr;
}

uint32_t roundup2(uint32_t x, uint32_t size) { return (x + size - 1) & ~(size - 1); }

/* analog (internal I2C) registers: kept so reads return what was written */
static uint8_t *regi2c(uint8_t block, uint8_t reg)
{
    return &regi2c_regs[block & 7][reg & 31];
}
uint8_t _regi2c_impl_read(uint8_t block, uint8_t host, uint8_t reg) { (void)host; return *regi2c(block, reg); }
uint8_t _regi2c_impl_read_mask(uint8_t block, uint8_t host, uint8_t reg, uint8_t msb, uint8_t lsb)
{
    (void)host;
    return (*regi2c(block, reg) >> lsb) & ((1u << (msb - lsb + 1)) - 1);
}
void _regi2c_impl_write(uint8_t block, uint8_t host, uint8_t reg, uint8_t data) { (void)host; *regi2c(block, reg) = data; }
void _regi2c_impl_write_mask(uint8_t block, uint8_t host, uint8_t reg, uint8_t msb, uint8_t lsb, uint8_t data)
{
    (void)host;
    uint8_t m = ((1u << (msb - lsb + 1)) - 1) << lsb;
    *regi2c(block, reg) = (*regi2c(block, reg) & ~m) | ((data << lsb) & m);
}

/* The radio's calibration routines: there is no analog radio to calibrate, so each entry of the table the PHY library
 * takes over (and partly replaces) returns 0. Except two that choose the channel. */
static uint32_t phy_nothing(void) { return 0; }
/* entry 27, rom_mhz2ieee: the channel of a frequency */
static uint32_t phy_channel_of(uint32_t mhz, uint32_t flags)
{
    (void)flags;
    return mhz == 2484 ? 14 : mhz > 2407 && mhz < 2484 ? (mhz - 2407) / 5 : 0;
}
/* entry 29, rom_bb_bss_cbw40_dig: on which side of a 40 MHz channel the main 20 MHz are. The chip's own registers for it are not
 * modelled: the emulated synthesizer (embeddyn's EspWifi.cs) takes it at 0x3FF4EFF8, where the chip has nothing. */
static uint32_t phy_main_is_upper(uint32_t upper) { *(volatile uint32_t *)0x3FF4EFF8 = upper; return 0; }
#define P4 phy_nothing, phy_nothing, phy_nothing, phy_nothing
#define P32 P4, P4, P4, P4, P4, P4, P4, P4
#define F(f) (uint32_t (*)(void))(void *)f
static uint32_t (*const phy_funcs[128])(void) = {
    P4, P4, P4, P4, P4, P4, phy_nothing, phy_nothing, phy_nothing, F(phy_channel_of),
    phy_nothing, F(phy_main_is_upper), phy_nothing, phy_nothing, P32, P32, P32 };
void *phy_get_romfuncs(void) { return (void *)phy_funcs; }
void rom_pbus_set_rxgain(void) { }

/* ======================================================================================================== */
/* GPIO matrix                                                                                               */
/* ======================================================================================================== */
static const uint8_t iomux_offset[40] = {
    0x44, 0x88, 0x40, 0x84, 0x48, 0x6c, 0x60, 0x64, 0x68, 0x54, 0x58, 0x5c, 0x34, 0x38, 0x30, 0x3c,
    0x4c, 0x50, 0x70, 0x74, 0x78, 0x7c, 0x80, 0x8c, 0x00, 0x24, 0x28, 0x2c, 0x00, 0x00, 0x00, 0x00,
    0x1c, 0x20, 0x14, 0x18, 0x04, 0x08, 0x0c, 0x10,
};

void gpio_matrix_in(uint32_t gpio, uint32_t signal, int inv)
{
    REG(GPIO_FUNC_IN_SEL(signal)) = (gpio & 0x3f) | (inv ? 1u << 6 : 0) | (1u << 7);
}

void gpio_matrix_out(uint32_t gpio, uint32_t signal, int out_inv, int oen_inv)
{
    if(gpio < 40) {
        REG(GPIO_FUNC_OUT_SEL(gpio)) = (signal & 0x1ff) | (out_inv ? 1u << 9 : 0) | (oen_inv ? 1u << 11 : 0);
    }
}

void gpio_pad_select_gpio(uint32_t pad)
{
    if(pad < 40 && iomux_offset[pad]) {
        uint32_t r = IO_MUX + iomux_offset[pad];
        REG(r) = (REG(r) & ~(7u << 12)) | (2u << 12);
        REG(GPIO_FUNC_OUT_SEL(pad)) = 0x100;
    }
}

void gpio_pad_pullup(uint32_t pad)
{
    if(pad < 40 && iomux_offset[pad]) {
        uint32_t r = IO_MUX + iomux_offset[pad];
        REG(r) = (REG(r) & ~(1u << 7)) | (1u << 8);
    }
}

/* ======================================================================================================== */
/* flash cache and MMU                                                                                       */
/* ======================================================================================================== */
void mmu_init(int cpu)
{
    uint32_t t = cpu ? MMU_TABLE_APP : MMU_TABLE_PRO;
    for(int i = 0; i < 256; i++) {
        REG(t + 4 * i) = MMU_INVALID;
    }
}

int cache_flash_mmu_set_rom(int cpu, int pid, uint32_t vaddr, uint32_t paddr, int psize, int num)
{
    (void)pid;
    (void)psize;
    uint32_t t = cpu ? MMU_TABLE_APP : MMU_TABLE_PRO;
    int base;
    if(vaddr >= 0x3f400000 && vaddr < 0x3f800000) {
        base = (vaddr - 0x3f400000) >> 16;
    } else if(vaddr >= 0x40000000 && vaddr < 0x41000000) {
        base = 64 + ((vaddr - 0x40000000) >> 16);
    } else {
        return 4;
    }
    for(int i = 0; i < num && base + i < 256; i++) {
        REG(t + 4 * (base + i)) = (paddr >> 16) + i;
    }
    return 0;
}

int cache_sram_mmu_set_rom(int cpu, int pid, uint32_t vaddr, uint32_t paddr, int psize, int num)
{
    (void)cpu; (void)pid; (void)vaddr; (void)paddr; (void)psize; (void)num;
    return 0;
}

void Cache_Flush_rom(int cpu)
{
    uint32_t r = cpu ? DPORT_APP_CACHE_CTRL : DPORT_PRO_CACHE_CTRL;
    REG(r) |= CACHE_FLUSH_ENA;
    while(!(REG(r) & CACHE_FLUSH_DONE)) {
    }
    REG(r) &= ~CACHE_FLUSH_ENA;
}

void Cache_Read_Enable_rom(int cpu)
{
    REG(cpu ? DPORT_APP_CACHE_CTRL : DPORT_PRO_CACHE_CTRL) |= CACHE_ENABLE;
}

void Cache_Read_Disable_rom(int cpu)
{
    REG(cpu ? DPORT_APP_CACHE_CTRL : DPORT_PRO_CACHE_CTRL) &= ~CACHE_ENABLE;
}

/* ======================================================================================================== */
/* SPI flash                                                                                                 */
/* ======================================================================================================== */
static void spi_wait(uint32_t spi)
{
    while(REG(spi + SPI_CMD)) {
    }
}

/* user-mode transaction on SPI1: command byte, optional 24-bit address, up to 64 bytes in or out */
static void flash_user(uint8_t cmd, int has_addr, uint32_t addr, const void *mosi, int mosi_len, void *miso,
                       int miso_len)
{
    uint32_t user = USR_COMMAND;
    spi_wait(SPI1);
    REG(SPI1 + SPI_USER2) = (7u << 28) | cmd;
    if(has_addr) {
        user |= USR_ADDR;
        REG(SPI1 + SPI_USER1) = 23u << 26;
        REG(SPI1 + SPI_ADDR) = (addr << 8) | 0xff;
    }
    if(mosi_len) {
        user |= USR_MOSI;
        REG(SPI1 + SPI_MOSI_DLEN) = mosi_len * 8 - 1;
        const uint8_t *s = mosi;
        for(int i = 0; i < (mosi_len + 3) / 4; i++) {
            uint32_t w = 0;
            for(int b = 0; b < 4 && i * 4 + b < mosi_len; b++) {
                w |= (uint32_t)s[i * 4 + b] << (8 * b);
            }
            REG(SPI1 + SPI_W0 + 4 * i) = w;
        }
    }
    if(miso_len) {
        user |= USR_MISO;
        REG(SPI1 + SPI_MISO_DLEN) = miso_len * 8 - 1;
    }
    REG(SPI1 + SPI_USER) = user;
    REG(SPI1 + SPI_CMD) = SPI_USR;
    spi_wait(SPI1);
    uint8_t *d = miso;
    for(int i = 0; i < miso_len; i++) {
        d[i] = REG(SPI1 + SPI_W0 + (i & ~3)) >> (8 * (i & 3));
    }
}

static void flash_read(uint32_t addr, void *dst, uint32_t len)
{
    uint8_t *d = dst;
    while(len) {
        uint32_t n = len > 64 ? 64 : len;
        flash_user(0x03, 1, addr, 0, 0, d, n);
        addr += n;
        d += n;
        len -= n;
    }
}

HI int esp_rom_spiflash_read_user_cmd(uint32_t *status, uint8_t cmd)
{
    uint8_t v = 0;
    flash_user(cmd, 0, 0, 0, 0, &v, 1);
    *status = v;
    return 0;
}

HI int esp_rom_spiflash_config_clk(uint8_t freqdiv, uint8_t spi)
{
    uint32_t r = (spi ? SPI0 : SPI1) + SPI_CLOCK;
    if(spi == 1) {
        r = SPI1 + SPI_CLOCK;
    } else {
        r = SPI0 + SPI_CLOCK;
    }
    REG(r) = freqdiv <= 1 ? (1u << 31) : ((freqdiv - 1u) << 12) | ((freqdiv / 2u - 1u) << 6) | (freqdiv - 1u);
    return 0;
}

HI int esp_rom_spiflash_config_param(uint32_t id, uint32_t size, uint32_t block, uint32_t sector, uint32_t page,
                                     uint32_t mask)
{
    g_rom_flashchip.device_id = id;
    g_rom_flashchip.chip_size = size;
    g_rom_flashchip.block_size = block;
    g_rom_flashchip.sector_size = sector;
    g_rom_flashchip.page_size = page;
    g_rom_flashchip.status_mask = mask;
    return 0;
}

HI void esp_rom_spiflash_select_qio_pins(uint8_t wp, uint32_t spiconfig) { (void)wp; (void)spiconfig; }
HI void esp_rom_spiflash_attach(uint32_t spiconfig, int legacy) { (void)spiconfig; (void)legacy; }
HI int esp_rom_spiflash_write_encrypted_enable(void) { return 0; }
HI int esp_rom_spiflash_prepare_encrypted_data(uint32_t addr, const uint32_t *data) { (void)addr; (void)data; return 0; }
HI int esp_rom_spiflash_write_encrypted_disable(void) { return 0; }

HI int esp_rom_spiflash_read(uint32_t addr, void *dst, uint32_t len)
{
    flash_read(addr, dst, len);
    return 0;
}

HI void ets_sha_enable(void)
{
    REG(DPORT_PERI_CLK_EN) |= 1u << 1;
    REG(DPORT_PERI_RST_EN) &= ~((1u << 1) | (1u << 4));
}

/* ======================================================================================================== */
/* CRC, MD5                                                                                                  */
/* ======================================================================================================== */
HI uint32_t crc32_le(uint32_t crc, const uint8_t *buf, uint32_t len)
{
    crc = ~crc;
    while(len--) {
        crc ^= *buf++;
        for(int i = 0; i < 8; i++) {
            crc = (crc >> 1) ^ (0xedb88320u & -(crc & 1));
        }
    }
    return ~crc;
}

/* CRC-8/MAXIM (reflected polynomial 0x8c, initial 0): the eFuse MAC checksum */
HI uint8_t esp_crc8(const uint8_t *p, uint32_t len)
{
    uint8_t crc = 0;
    while(len--) {
        uint8_t b = *p++;
        for(int i = 0; i < 8; i++) {
            uint8_t mix = (crc ^ b) & 1;
            crc >>= 1;
            if(mix) {
                crc ^= 0x8c;
            }
            b >>= 1;
        }
    }
    return crc;
}

typedef struct {
    uint32_t buf[4];
    uint32_t bits[2];
    uint8_t in[64];
} md5_ctx_t;

#define F1(x, y, z) (z ^ (x & (y ^ z)))
#define F2(x, y, z) F1(z, x, y)
#define F3(x, y, z) (x ^ y ^ z)
#define F4(x, y, z) (y ^ (x | ~z))
#define STEP(f, w, x, y, z, data, s) (w += f(x, y, z) + data, w = w << s | w >> (32 - s), w += x)

HI static void md5_transform(uint32_t buf[4], const uint32_t in[16])
{
    uint32_t a = buf[0], b = buf[1], c = buf[2], d = buf[3];
    STEP(F1, a, b, c, d, in[0] + 0xd76aa478, 7); STEP(F1, d, a, b, c, in[1] + 0xe8c7b756, 12);
    STEP(F1, c, d, a, b, in[2] + 0x242070db, 17); STEP(F1, b, c, d, a, in[3] + 0xc1bdceee, 22);
    STEP(F1, a, b, c, d, in[4] + 0xf57c0faf, 7); STEP(F1, d, a, b, c, in[5] + 0x4787c62a, 12);
    STEP(F1, c, d, a, b, in[6] + 0xa8304613, 17); STEP(F1, b, c, d, a, in[7] + 0xfd469501, 22);
    STEP(F1, a, b, c, d, in[8] + 0x698098d8, 7); STEP(F1, d, a, b, c, in[9] + 0x8b44f7af, 12);
    STEP(F1, c, d, a, b, in[10] + 0xffff5bb1, 17); STEP(F1, b, c, d, a, in[11] + 0x895cd7be, 22);
    STEP(F1, a, b, c, d, in[12] + 0x6b901122, 7); STEP(F1, d, a, b, c, in[13] + 0xfd987193, 12);
    STEP(F1, c, d, a, b, in[14] + 0xa679438e, 17); STEP(F1, b, c, d, a, in[15] + 0x49b40821, 22);
    STEP(F2, a, b, c, d, in[1] + 0xf61e2562, 5); STEP(F2, d, a, b, c, in[6] + 0xc040b340, 9);
    STEP(F2, c, d, a, b, in[11] + 0x265e5a51, 14); STEP(F2, b, c, d, a, in[0] + 0xe9b6c7aa, 20);
    STEP(F2, a, b, c, d, in[5] + 0xd62f105d, 5); STEP(F2, d, a, b, c, in[10] + 0x02441453, 9);
    STEP(F2, c, d, a, b, in[15] + 0xd8a1e681, 14); STEP(F2, b, c, d, a, in[4] + 0xe7d3fbc8, 20);
    STEP(F2, a, b, c, d, in[9] + 0x21e1cde6, 5); STEP(F2, d, a, b, c, in[14] + 0xc33707d6, 9);
    STEP(F2, c, d, a, b, in[3] + 0xf4d50d87, 14); STEP(F2, b, c, d, a, in[8] + 0x455a14ed, 20);
    STEP(F2, a, b, c, d, in[13] + 0xa9e3e905, 5); STEP(F2, d, a, b, c, in[2] + 0xfcefa3f8, 9);
    STEP(F2, c, d, a, b, in[7] + 0x676f02d9, 14); STEP(F2, b, c, d, a, in[12] + 0x8d2a4c8a, 20);
    STEP(F3, a, b, c, d, in[5] + 0xfffa3942, 4); STEP(F3, d, a, b, c, in[8] + 0x8771f681, 11);
    STEP(F3, c, d, a, b, in[11] + 0x6d9d6122, 16); STEP(F3, b, c, d, a, in[14] + 0xfde5380c, 23);
    STEP(F3, a, b, c, d, in[1] + 0xa4beea44, 4); STEP(F3, d, a, b, c, in[4] + 0x4bdecfa9, 11);
    STEP(F3, c, d, a, b, in[7] + 0xf6bb4b60, 16); STEP(F3, b, c, d, a, in[10] + 0xbebfbc70, 23);
    STEP(F3, a, b, c, d, in[13] + 0x289b7ec6, 4); STEP(F3, d, a, b, c, in[0] + 0xeaa127fa, 11);
    STEP(F3, c, d, a, b, in[3] + 0xd4ef3085, 16); STEP(F3, b, c, d, a, in[6] + 0x04881d05, 23);
    STEP(F3, a, b, c, d, in[9] + 0xd9d4d039, 4); STEP(F3, d, a, b, c, in[12] + 0xe6db99e5, 11);
    STEP(F3, c, d, a, b, in[15] + 0x1fa27cf8, 16); STEP(F3, b, c, d, a, in[2] + 0xc4ac5665, 23);
    STEP(F4, a, b, c, d, in[0] + 0xf4292244, 6); STEP(F4, d, a, b, c, in[7] + 0x432aff97, 10);
    STEP(F4, c, d, a, b, in[14] + 0xab9423a7, 15); STEP(F4, b, c, d, a, in[5] + 0xfc93a039, 21);
    STEP(F4, a, b, c, d, in[12] + 0x655b59c3, 6); STEP(F4, d, a, b, c, in[3] + 0x8f0ccc92, 10);
    STEP(F4, c, d, a, b, in[10] + 0xffeff47d, 15); STEP(F4, b, c, d, a, in[1] + 0x85845dd1, 21);
    STEP(F4, a, b, c, d, in[8] + 0x6fa87e4f, 6); STEP(F4, d, a, b, c, in[15] + 0xfe2ce6e0, 10);
    STEP(F4, c, d, a, b, in[6] + 0xa3014314, 15); STEP(F4, b, c, d, a, in[13] + 0x4e0811a1, 21);
    STEP(F4, a, b, c, d, in[4] + 0xf7537e82, 6); STEP(F4, d, a, b, c, in[11] + 0xbd3af235, 10);
    STEP(F4, c, d, a, b, in[2] + 0x2ad7d2bb, 15); STEP(F4, b, c, d, a, in[9] + 0xeb86d391, 21);
    buf[0] += a; buf[1] += b; buf[2] += c; buf[3] += d;
}

HI void esp_rom_md5_init(md5_ctx_t *ctx)
{
    ctx->buf[0] = 0x67452301;
    ctx->buf[1] = 0xefcdab89;
    ctx->buf[2] = 0x98badcfe;
    ctx->buf[3] = 0x10325476;
    ctx->bits[0] = ctx->bits[1] = 0;
}

HI void esp_rom_md5_update(md5_ctx_t *ctx, const void *data, uint32_t len)
{
    const uint8_t *p = data;
    uint32_t t = ctx->bits[0];
    if((ctx->bits[0] = t + (len << 3)) < t) {
        ctx->bits[1]++;
    }
    ctx->bits[1] += len >> 29;
    t = (t >> 3) & 0x3f;
    while(len) {
        uint32_t n = 64 - t < len ? 64 - t : len;
        memcpy(ctx->in + t, p, n);
        t += n;
        p += n;
        len -= n;
        if(t == 64) {
            md5_transform(ctx->buf, (const uint32_t *)ctx->in);
            t = 0;
        }
    }
}

HI void esp_rom_md5_final(uint8_t digest[16], md5_ctx_t *ctx)
{
    uint32_t count = (ctx->bits[0] >> 3) & 0x3f;
    uint8_t *p = ctx->in + count;
    *p++ = 0x80;
    count = 63 - count;
    if(count < 8) {
        memset(p, 0, count);
        md5_transform(ctx->buf, (const uint32_t *)ctx->in);
        memset(ctx->in, 0, 56);
    } else {
        memset(p, 0, count - 8);
    }
    ((uint32_t *)ctx->in)[14] = ctx->bits[0];
    ((uint32_t *)ctx->in)[15] = ctx->bits[1];
    md5_transform(ctx->buf, (const uint32_t *)ctx->in);
    memcpy(digest, ctx->buf, 16);
}

/* ======================================================================================================== */
/* boot                                                                                                      */
/* ======================================================================================================== */
static const char *reset_reason_name(uint32_t r)
{
    switch(r) {
    case 1: return "POWERON_RESET";
    case 3: return "SW_RESET";
    case 4: return "OWDT_RESET";
    case 5: return "DEEPSLEEP_RESET";
    case 6: return "SDIO_RESET";
    case 7: return "TG0WDT_SYS_RESET";
    case 8: return "TG1WDT_SYS_RESET";
    case 9: return "RTCWDT_SYS_RESET";
    case 10: return "INTRUSION_RESET";
    case 11: return "TGWDT_CPU_RESET";
    case 12: return "SW_CPU_RESET";
    case 13: return "RTCWDT_CPU_RESET";
    case 14: return "EXT_CPU_RESET";
    case 15: return "RTCWDT_BROWN_OUT_RESET";
    case 16: return "RTCWDT_RTC_RESET";
    default: return "NO_MEAN";
    }
}

static int loadable(uint32_t a, uint32_t len)
{
    uint32_t e = a + len;
    return (a >= 0x3ffae000 && e <= 0x40000000) || (a >= 0x40070000 && e <= 0x400c0000) ||
           (a >= 0x3ff80000 && e <= 0x3ff82000) || (a >= 0x400c0000 && e <= 0x400c2000) ||
           (a >= 0x50000000 && e <= 0x50002000);
}

void rom_fatal(uint32_t cause, uint32_t pc, uint32_t vaddr)
{
    putc1_fn = ets_write_char_uart;
    ets_printf("\nROM exception: cause %d, pc 0x%08x, excvaddr 0x%08x\n", cause, pc, vaddr);
    for(;;) {
    }
}

static void boot_image(uint32_t offset)
{
    uint8_t hdr[24];
    flash_read(offset, hdr, sizeof(hdr));
    if(hdr[0] != 0xe9) {
        ets_printf("invalid header: 0x%02x%02x%02x%02x\n", hdr[3], hdr[2], hdr[1], hdr[0]);
        for(;;) {
            ets_delay_us(1000000);
            ets_printf("invalid header: 0x%02x%02x%02x%02x\n", hdr[3], hdr[2], hdr[1], hdr[0]);
        }
    }
    static const char *const modes[] = { "QIO", "QOUT", "DIO", "DOUT" };
    ets_printf("mode:%s, clock div:%d\n", hdr[2] < 4 ? modes[hdr[2]] : "DIO", (hdr[3] & 0xf) == 0xf ? 1 : 2);
    uint32_t entry = hdr[4] | hdr[5] << 8 | hdr[6] << 16 | (uint32_t)hdr[7] << 24;
    uint32_t pos = offset + 24;
    for(int i = 0; i < hdr[1]; i++) {
        uint32_t seg[2];
        flash_read(pos, seg, 8);
        pos += 8;
        ets_printf("load:0x%08x,len:%d\n", seg[0], seg[1]);
        if(loadable(seg[0], seg[1])) {
            flash_read(pos, (void *)seg[0], seg[1]);
        }
        pos += seg[1];
    }
    ets_printf("entry 0x%08x\n", entry);
    uart_tx_flush(0);
    rom_jump(entry, 0x3ffe3f00);
}

void rom_main_pro(void)
{
    extern uint8_t _rom_bss_start[], _rom_bss_end[];
    for(uint8_t *p = _rom_bss_start; p < _rom_bss_end; p++) {
        *p = 0;
    }
    g_ticks_per_us_pro = g_ticks_per_us_app = 40;
    putc1_fn = ets_write_char_uart;
    g_rom_flashchip.device_id = 0x1640c8;
    g_rom_flashchip.chip_size = 4 * 1024 * 1024;
    g_rom_flashchip.block_size = 64 * 1024;
    g_rom_flashchip.sector_size = 4 * 1024;
    g_rom_flashchip.page_size = 256;
    g_rom_flashchip.status_mask = 0xffff;

    uint32_t reason = rtc_get_reset_reason(0);
    ets_printf("ets Jul 29 2019 12:21:46\n\nrst:0x%x (%s),boot:0x13 (SPI_FAST_FLASH_BOOT)\n", reason,
               reset_reason_name(reason));
    ets_printf("configsip: 0, SPIWP:0xee\n");
    ets_printf("clk_drv:0x00,q_drv:0x00,d_drv:0x00,cs0_drv:0x00,hd_drv:0x00,wp_drv:0x00\n");
    boot_image(0x1000);
}

void rom_main_app(void)
{
    /* the APP CPU parks in the ROM until the PRO CPU hands it an entry point */
    uint32_t a;
    while(!(a = appcpu_boot_addr)) {
    }
    rom_jump(a, 0x3ffe7f00);
}

/* ======================================================================================================== */
/* Bluetooth controller                                                                                      */
/* ======================================================================================================== */
/* The real controller is mostly mask ROM code that is not public. An emulator that has a controller of its own (a model with a
 * mailbox at 0x3FF7F000) sends the library's entry points here instead: a task that carries HCI packets between the mailbox and the
 * host stack of the firmware. Without such a model nothing of this runs.
 *   +0x00 W address of a packet of the host   +0x04 W its length, takes it   +0x08 R length of the next packet for the host, 0: none
 *   +0x0C W address to put it at, takes it    +0x10 R 1: tell the host it may send, clears itself   +0x14 mode
 *   +0x20 .. four words the shim keeps: the OS functions, the host's callbacks, the semaphore, the packet buffer */
#define BT_BOX ((volatile uint32_t *)0x3FF7F000)
#define BT_ENTRY __attribute__((used, retain))
struct bt_host { void (*can_send)(void); int (*receive)(uint8_t *data, uint16_t length); };
typedef void *(*bt_semphr_create)(uint32_t max, uint32_t init);
typedef int (*bt_semphr_take)(void *semphr, uint32_t ms);
typedef int (*bt_task_create)(void *func, const char *name, uint32_t stack, void *param, uint32_t prio, void *handle, uint32_t core);
typedef void *(*bt_malloc)(uint32_t size);

BT_ENTRY uint32_t rom_bt_zero(void) { return 0; }
BT_ENTRY uint32_t rom_bt_one(void) { return 1; }
/* the mode of the configuration (esp_bt_controller_config_t), which is asked for again before the controller is enabled */
BT_ENTRY uint32_t rom_bt_init(uint32_t mask, const uint8_t *config) { (void)mask; BT_BOX[5] = config[20]; return 0; }
BT_ENTRY uint32_t rom_bt_mode(void) { return BT_BOX[5]; }
BT_ENTRY uint32_t rom_bt_osi(const uint32_t *funcs) { BT_BOX[8] = (uint32_t)funcs; return 0; }
BT_ENTRY uint32_t rom_bt_host(const struct bt_host *host) { BT_BOX[9] = (uint32_t)host; return 0; }
BT_ENTRY void rom_bt_send(const uint8_t *data, uint16_t length) { BT_BOX[0] = (uint32_t)data; BT_BOX[1] = length; }
BT_ENTRY uint32_t rom_bt_disable(void) { BT_BOX[5] = 0; return 0; }

static void bt_task(void *unused)
{
    (void)unused;
    const uint32_t *funcs = (const uint32_t *)BT_BOX[8];
    uint8_t *packet = (uint8_t *)BT_BOX[11];
    for (;;) {
        uint32_t length;
        ((bt_semphr_take)funcs[0x2C / 4])((void *)BT_BOX[10], 1);
        const struct bt_host *host = (const struct bt_host *)BT_BOX[9];
        while (host && (length = BT_BOX[2])) {
            BT_BOX[3] = (uint32_t)packet;
            host->receive(packet, length);
        }
        if (host && BT_BOX[4] && host->can_send) {
            host->can_send();
        }
    }
}

BT_ENTRY uint32_t rom_bt_enable(uint32_t mode)
{
    const uint32_t *funcs = (const uint32_t *)BT_BOX[8];
    BT_BOX[5] = mode;
    if (!BT_BOX[10]) {
        BT_BOX[11] = (uint32_t)((bt_malloc)funcs[0x70 / 4])(1100);
        BT_BOX[10] = (uint32_t)((bt_semphr_create)funcs[0x1C / 4])(1, 0);
        ((bt_task_create)funcs[0x5C / 4])(bt_task, "btController", 3584, 0, 23, 0, 0);
    }
    return 0;
}
