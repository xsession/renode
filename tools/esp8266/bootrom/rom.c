/*
 * Behavioural ESP8266 boot ROM for Renode.
 *
 * At reset it does what the mask ROM does for a flash boot: print the banner with the reset cause,
 * read the image header at flash offset 0 (magic 0xE9, segment count, entry), copy the segments into
 * IRAM/DRAM/RTC memory and jump to the entry point. Its library part implements the ROM functions the
 * Espressif SDKs link against at their real addresses (rom_table.S): flash access through the SPI0
 * flash controller, the UART helpers, ets_io_vprintf, the analog I2C register helpers, string and memory
 * functions; libgcc provides the soft-float and 64-bit helpers.
 *
 * This is not Espressif code; it only follows the documented interfaces.
 * Copyright (c) 2026 embeddyn contributors. MIT License.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#define REG(a) (*(volatile uint32_t *)(a))

#define UART_FIFO(i)    REG(0x60000000 + (i) * 0xF00)
#define UART_CLKDIV(i)  REG(0x60000014 + (i) * 0xF00)
#define UART_STATUS(i)  REG(0x6000001C + (i) * 0xF00)

#define SPI0_CMD        REG(0x60000200)
#define SPI0_ADDR       REG(0x60000204)
#define SPI0_RD_STATUS  REG(0x60000210)
#define SPI0_W(n)       REG(0x60000240 + 4 * (n))

#define GPIO_IN         REG(0x60000318)
#define RTC_STATE1      REG(0x60000714)
#define DPORT_CACHE     REG(0x3FF0000C)

/* analog blocks behind the internal I2C bus: a plain register file in the platform (analog_i2c) */
#define ANALOG_I2C(block, reg) REG(0x60002000 + (((block) & 0xF) << 8) + (((reg) & 0x3F) << 2))

#define FLASH_READ  (1u << 31)
#define FLASH_WREN  (1u << 30)
#define FLASH_RDSR  (1u << 27)
#define FLASH_WRSR  (1u << 26)
#define FLASH_PP    (1u << 25)
#define FLASH_SE    (1u << 24)

typedef struct {
    uint32_t device_id;
    uint32_t chip_size;
    uint32_t block_size;
    uint32_t sector_size;
    uint32_t page_size;
    uint32_t status_mask;
} flash_chip_t;

void rom_jump(uint32_t entry);

/* ---------------- memory and string functions ---------------- */

void *rom_memcpy(void *d, const void *s, size_t n)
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

void *rom_memmove(void *d, const void *s, size_t n)
{
    uint8_t *dp = d;
    const uint8_t *sp = s;
    if(dp < sp || dp >= sp + n) {
        return rom_memcpy(d, s, n);
    }
    while(n--) {
        dp[n] = sp[n];
    }
    return d;
}

void *rom_memset(void *d, int c, size_t n)
{
    uint8_t *dp = d;
    while(n--) {
        *dp++ = (uint8_t)c;
    }
    return d;
}

void rom_bzero(void *d, size_t n)
{
    rom_memset(d, 0, n);
}

int rom_memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    for(size_t i = 0; i < n; i++) {
        if(x[i] != y[i]) {
            return x[i] - y[i];
        }
    }
    return 0;
}

size_t rom_strlen(const char *s)
{
    size_t n = 0;
    while(s[n]) {
        n++;
    }
    return n;
}

int rom_strcmp(const char *a, const char *b)
{
    while(*a && *a == *b) {
        a++;
        b++;
    }
    return (uint8_t)*a - (uint8_t)*b;
}

int rom_strncmp(const char *a, const char *b, size_t n)
{
    for(size_t i = 0; i < n; i++) {
        if(a[i] != b[i] || !a[i]) {
            return (uint8_t)a[i] - (uint8_t)b[i];
        }
    }
    return 0;
}

char *rom_strcpy(char *d, const char *s)
{
    char *r = d;
    while((*d++ = *s++)) {
    }
    return r;
}

char *rom_strncpy(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for(; i < n && s[i]; i++) {
        d[i] = s[i];
    }
    for(; i < n; i++) {
        d[i] = 0;
    }
    return d;
}

char *rom_strstr(const char *h, const char *n)
{
    size_t ln = rom_strlen(n);
    if(!ln) {
        return (char *)h;
    }
    for(; *h; h++) {
        if(!rom_strncmp(h, n, ln)) {
            return (char *)h;
        }
    }
    return 0;
}

/* ---------------- UART and printf ---------------- */

static int rom_putc(int c)
{
    if(c == '\n') {
        UART_FIFO(0) = '\r';
    }
    UART_FIFO(0) = (uint8_t)c;
    return c;
}

void uart_div_modify_impl(uint32_t uart, uint32_t div)
{
    UART_CLKDIV(uart) = div & 0xFFFFF;
}

int uart_rx_one_char_impl(uint8_t *c)
{
    if(UART_STATUS(0) & 0xFF) {
        *c = (uint8_t)UART_FIFO(0);
        return 0;
    }
    return 1;
}

static void put_num(int (*putc)(int), unsigned long long v, unsigned base, int upper, int width, char pad, int neg)
{
    char buf[24];
    int n = 0;
    do {
        unsigned d = (unsigned)(v % base);
        buf[n++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
        v /= base;
    } while(v);
    if(neg) {
        if(pad == '0') {
            putc('-');
        } else {
            buf[n++] = '-';
        }
        width--;
    }
    for(int i = n; i < width; i++) {
        putc(pad);
    }
    while(n) {
        putc(buf[--n]);
    }
}

int ets_io_vprintf_impl(int (*putc)(int), const char *fmt, va_list ap)
{
    for(; *fmt; fmt++) {
        if(*fmt != '%') {
            putc(*fmt);
            continue;
        }
        fmt++;
        char pad = ' ';
        int width = 0, longs = 0;
        if(*fmt == '-') {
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
        while(*fmt == 'l') {
            longs++;
            fmt++;
        }
        switch(*fmt) {
        case 'd':
        case 'i': {
            long long v = longs > 1 ? va_arg(ap, long long) : va_arg(ap, int);
            put_num(putc, v < 0 ? -v : v, 10, 0, width, pad, v < 0);
            break;
        }
        case 'u':
            put_num(putc, longs > 1 ? va_arg(ap, unsigned long long) : va_arg(ap, unsigned), 10, 0, width, pad, 0);
            break;
        case 'x':
        case 'X':
            put_num(putc, longs > 1 ? va_arg(ap, unsigned long long) : va_arg(ap, unsigned), 16, *fmt == 'X', width, pad, 0);
            break;
        case 'p':
            putc('0');
            putc('x');
            put_num(putc, va_arg(ap, unsigned), 16, 0, 8, '0', 0);
            break;
        case 'c':
            putc(va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            int n = 0;
            for(; s && *s; s++, n++) {
                putc(*s);
            }
            for(; n < width; n++) {
                putc(' ');
            }
            break;
        }
        case '%':
            putc('%');
            break;
        case 0:
            return 0;
        default:
            putc('%');
            putc(*fmt);
            break;
        }
    }
    return 0;
}

static void rom_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    ets_io_vprintf_impl(rom_putc, fmt, ap);
    va_end(ap);
}

/* ---------------- SPI flash ---------------- */

static uint32_t flash_status_value;

uint32_t Wait_SPI_Idle_impl(void *chip)
{
    (void)chip;
    while(SPI0_CMD) {
    }
    return 0;
}

int SPI_write_enable_impl(void *chip)
{
    Wait_SPI_Idle_impl(chip);
    SPI0_CMD = FLASH_WREN;
    Wait_SPI_Idle_impl(chip);
    return 0;
}

int SPI_read_status_impl(void *chip, uint32_t *status)
{
    Wait_SPI_Idle_impl(chip);
    SPI0_RD_STATUS = 0;
    SPI0_CMD = FLASH_RDSR;
    Wait_SPI_Idle_impl(chip);
    *status = SPI0_RD_STATUS & 0xFFFF;
    return 0;
}

int SPI_write_status_impl(void *chip, uint32_t status)
{
    Wait_SPI_Idle_impl(chip);
    SPI0_RD_STATUS = status;
    SPI0_CMD = FLASH_WRSR;
    Wait_SPI_Idle_impl(chip);
    flash_status_value = status;
    return 0;
}

int Enable_QMode_impl(void *chip)
{
    (void)chip;
    return 0;
}

int Disable_QMode_impl(void *chip)
{
    (void)chip;
    return 0;
}

int SPI_read_data_impl(void *chip, uint32_t addr, void *buf, uint32_t len)
{
    uint8_t *d = buf;
    while(len) {
        uint32_t n = len > 32 ? 32 : len;
        Wait_SPI_Idle_impl(chip);
        SPI0_ADDR = (addr & 0xFFFFFF) | (n << 24);
        SPI0_CMD = FLASH_READ;
        Wait_SPI_Idle_impl(chip);
        for(uint32_t i = 0; i < n; i++) {
            d[i] = (uint8_t)(SPI0_W(i / 4) >> (8 * (i & 3)));
        }
        d += n;
        addr += n;
        len -= n;
    }
    return 0;
}

int SPI_page_program_impl(void *chip, uint32_t addr, void *buf, uint32_t len)
{
    const uint8_t *s = buf;
    while(len) {
        /* never cross a 256-byte page, at most 32 bytes per command */
        uint32_t room = 256 - (addr & 0xFF);
        uint32_t n = len > 32 ? 32 : len;
        if(n > room) {
            n = room;
        }
        for(uint32_t w = 0; w < 8; w++) {
            uint32_t v = 0;
            for(uint32_t b = 0; b < 4; b++) {
                uint32_t i = w * 4 + b;
                v |= (uint32_t)(i < n ? s[i] : 0xFF) << (8 * b);
            }
            SPI0_W(w) = v;
        }
        SPI_write_enable_impl(chip);
        SPI0_ADDR = (addr & 0xFFFFFF) | (n << 24);
        SPI0_CMD = FLASH_PP;
        Wait_SPI_Idle_impl(chip);
        s += n;
        addr += n;
        len -= n;
    }
    return 0;
}

int SPI_sector_erase_impl(void *chip, uint32_t addr)
{
    SPI_write_enable_impl(chip);
    SPI0_ADDR = addr & 0xFFFFFF;
    SPI0_CMD = FLASH_SE;
    Wait_SPI_Idle_impl(chip);
    return 0;
}

int SPIRead_impl(uint32_t addr, void *dst, uint32_t size)
{
    return SPI_read_data_impl(0, addr, dst, size);
}

int SPIWrite_impl(uint32_t addr, const uint8_t *src, uint32_t size)
{
    return SPI_page_program_impl(0, addr, (void *)src, size);
}

int SPIEraseSector_impl(uint32_t sector)
{
    return SPI_sector_erase_impl(0, sector * 4096);
}

void Cache_Read_Enable_impl(uint8_t map, uint8_t p, uint8_t v)
{
    (void)v;
    DPORT_CACHE = (DPORT_CACHE & ~0x3FFu) | (1u << 8) | ((uint32_t)(map & 1) << 1) | ((uint32_t)(p & 1) << 0);
}

void Cache_Read_Disable_impl(void)
{
    DPORT_CACHE &= ~(1u << 8);
}

/* ---------------- GPIO, DMA descriptors, analog I2C ---------------- */

uint32_t gpio_input_get_impl(void)
{
    return GPIO_IN & 0xFFFF;
}

void gpio_pin_wakeup_enable_impl(uint32_t pin, uint32_t type)
{
    (void)pin;
    (void)type;
}

void gpio_pin_wakeup_disable_impl(void)
{
}

/* DMA descriptors: size 12 bits, length 12, offset 5, start of frame, end of frame, owner; the buffer; the next one */
typedef struct lldesc { volatile uint32_t word; uint8_t *buffer; struct lldesc *next; } lldesc_t;

/* cuts a block of memory into buffers of one size and links a descriptor to each */
uint32_t lldesc_build_chain_impl(uint8_t *descriptors, uint32_t descriptors_size, uint8_t *memory, uint32_t memory_size, uint32_t size,
                                 uint8_t owner, lldesc_t **head, lldesc_t **tail)
{
    lldesc_t *d = (lldesc_t *)descriptors;
    uint32_t count = size ? memory_size / size : 0;
    if (count > descriptors_size / sizeof(lldesc_t))
        count = descriptors_size / sizeof(lldesc_t);
    if (!count) {
        *head = *tail = 0;
        return 0;
    }
    for (uint32_t i = 0; i < count; i++) {
        d[i].buffer = memory + i * size;
        d[i].word = (size & 0xFFF) | (size & 0xFFF) << 12 | (uint32_t)(owner & 1) << 31;
        d[i].next = i + 1 < count ? &d[i + 1] : 0;
    }
    *head = d;
    *tail = &d[count - 1];
    return count;
}

/* the n-th descriptor of a chain, the first is number 1 */
lldesc_t *lldesc_num2link_impl(lldesc_t *head, uint16_t n)
{
    while (head && n-- > 1)
        head = head->next;
    return head;
}

void lldesc_set_owner_impl(lldesc_t *head, uint16_t n, uint8_t owner)
{
    for (; head && n; n--, head = head->next)
        head->word = (head->word & 0x7FFFFFFF) | (uint32_t)(owner & 1) << 31;
}

uint8_t rom_i2c_readReg_impl(uint8_t block, uint8_t host, uint8_t reg)
{
    (void)host;
    return (uint8_t)ANALOG_I2C(block, reg);
}

uint8_t rom_i2c_readReg_Mask_impl(uint8_t block, uint8_t host, uint8_t reg, uint8_t msb, uint8_t lsb)
{
    return (uint8_t)((rom_i2c_readReg_impl(block, host, reg) >> lsb) & ((1u << (msb - lsb + 1)) - 1));
}

void rom_i2c_writeReg_impl(uint8_t block, uint8_t host, uint8_t reg, uint8_t data)
{
    (void)host;
    ANALOG_I2C(block, reg) = data;
}

void rom_i2c_writeReg_Mask_impl(uint8_t block, uint8_t host, uint8_t reg, uint8_t msb, uint8_t lsb, uint8_t data)
{
    uint32_t mask = ((1u << (msb - lsb + 1)) - 1) << lsb;
    uint32_t v = rom_i2c_readReg_impl(block, host, reg);
    rom_i2c_writeReg_impl(block, host, reg, (uint8_t)((v & ~mask) | (((uint32_t)data << lsb) & mask)));
}

uint32_t xthal_get_ccount_impl(void)
{
    uint32_t c;
    __asm__ volatile("rsr %0, ccount" : "=a"(c));
    return c;
}

/* ---------------- boot ---------------- */

void rom_fatal(uint32_t cause, uint32_t pc, uint32_t vaddr)
{
    rom_printf("\nFatal exception (%d): epc1=0x%08x, excvaddr=0x%08x\n", cause, pc, vaddr);
    for(;;) {
    }
}

typedef struct {
    uint8_t magic;
    uint8_t segments;
    uint8_t mode;
    uint8_t size_freq;
    uint32_t entry;
} image_header_t;

void rom_main(void)
{
    uint32_t cause = RTC_STATE1 & 0xF;
    uint8_t buf[16] __attribute__((aligned(4)));

    UART_CLKDIV(0) = 80000000 / 74880;
    rom_printf("\n ets Jan  8 2013,rst cause:%d, boot mode:(3,6)\n\n", cause ? cause : 1);

    SPIRead_impl(0, buf, 8);
    image_header_t *h = (image_header_t *)buf;
    if(h->magic != 0xE9) {
        rom_printf("no image in flash (magic 0x%02x)\n", h->magic);
        for(;;) {
        }
    }
    uint32_t entry = h->entry;
    uint32_t count = h->segments;
    uint32_t off = 8;
    uint8_t sum = 0xEF;
    for(uint32_t i = 0; i < count; i++) {
        uint32_t seg[2];
        SPIRead_impl(off, seg, 8);
        off += 8;
        rom_printf("load 0x%08x, len %d, room 16 \n", seg[0], seg[1]);
        SPIRead_impl(off, (void *)seg[0], seg[1]);
        for(uint32_t j = 0; j < seg[1]; j++) {
            sum ^= ((uint8_t *)seg[0])[j];
        }
        off += seg[1];
    }
    /* the checksum byte ends the 16-byte padded image */
    off = (off + 16) & ~15u;
    SPIRead_impl(off - 1, buf, 1);
    rom_printf("csum 0x%02x\n", sum);
    if(buf[0] != sum) {
        rom_printf("csum err\n");
    }
    rom_jump(entry);
}
