/* RP2040 behavioural boot ROM for Renode: the core 0 boot path and the ROM functions the Pico SDK uses (bit and memory helpers, flash access, soft float/double tables).
 * The core 1 launch protocol is in rom_start.S. Own implementation from the RP2040 datasheet's description of the ROM; the float routines use libgcc/libm. */
#include <stdint.h>
#include <math.h>

#define REG(a) (*(volatile uint32_t *)(a))
#define WD_SCRATCH(n) REG(0x4005800c + 4 * (n))
#define XIP_BASE 0x10000000u
#define BOOT2_RAM 0x20041f00u


/* ---- boot ---- */

static void __attribute__((noreturn)) bootsel_wait(void)
{
    /* no USB mass storage here: park the core, as a blank chip would sit in BOOTSEL mode */
    for(;;)
        __asm volatile("wfi");
}

/* core 0: a watchdog-requested reboot to an address, else copy boot2 (the first 256 flash bytes) to SRAM */
uint64_t core0_boot(void)
{
    uint32_t magic = 0xb007c0d3u;
    if(WD_SCRATCH(4) == magic && (WD_SCRATCH(5) ^ -magic) == WD_SCRATCH(7)) {
        WD_SCRATCH(4) = 0;
        uint32_t pc = WD_SCRATCH(7), sp = WD_SCRATCH(6);
        if(!pc)
            bootsel_wait();
        return (uint64_t)sp << 32 | pc;
    }
    const uint32_t *src = (const uint32_t *)XIP_BASE;
    if(src[0] == 0xffffffffu && src[1] == 0xffffffffu)
        bootsel_wait();
    uint32_t *dst = (uint32_t *)BOOT2_RAM;
    for(int i = 0; i < 64; i++)
        dst[i] = src[i];
    return (uint64_t)BOOT2_RAM << 32 | (BOOT2_RAM | 1);       /* boot2 runs with its stack just below itself */
}

/* ---- bit and memory helpers ---- */

uint32_t rom_popcount32(uint32_t x) { return __builtin_popcount(x); }
uint32_t rom_reverse32(uint32_t x)
{
    uint32_t r = 0;
    for(int i = 0; i < 32; i++, x >>= 1)
        r = r << 1 | (x & 1);
    return r;
}
uint32_t rom_clz32(uint32_t x) { return x ? __builtin_clz(x) : 32; }
uint32_t rom_ctz32(uint32_t x) { return x ? __builtin_ctz(x) : 32; }

uint8_t *rom_memset(uint8_t *p, uint8_t c, uint32_t n)
{
    for(uint32_t i = 0; i < n; i++)
        p[i] = c;
    return p;
}
uint32_t *rom_memset4(uint32_t *p, uint8_t c, uint32_t n)
{
    uint32_t w = c * 0x01010101u;
    for(uint32_t i = 0; i < n / 4; i++)
        p[i] = w;
    return p;
}
uint8_t *rom_memcpy(uint8_t *d, const uint8_t *s, uint32_t n)
{
    for(uint32_t i = 0; i < n; i++)
        d[i] = s[i];
    return d;
}
uint32_t *rom_memcpy44(uint32_t *d, const uint32_t *s, uint32_t n)
{
    for(uint32_t i = 0; i < n / 4; i++)
        d[i] = s[i];
    return d;
}

/* ---- flash: the external flash is the memory at XIP_BASE; programming can only clear bits ---- */

void rom_flash_nop(void) {}

/* flash_exit_xip / connect_internal_flash: the SSI back to standard SPI, 8-bit frames, transmit and receive (the
 * SDK then talks to the flash directly, e.g. for its unique ID) */
void rom_flash_exit_xip(void)
{
    REG(0x18000008) = 0;                    /* SSIENR */
    REG(0x18000000) = 7u << 16;             /* CTRLR0: DFS_32 = 8 bits, TMOD = TX and RX, standard frame format */
    REG(0x18000014) = 6;                    /* BAUDR */
    REG(0x18000010) = 1;                    /* SER */
    REG(0x18000008) = 1;
}
void rom_flash_range_erase(uint32_t addr, uint32_t count, uint32_t block_size, uint8_t block_cmd)
{
    (void)block_size; (void)block_cmd;
    addr &= ~0xfffu;
    count = (count + 0xfffu) & ~0xfffu;
    volatile uint32_t *p = (volatile uint32_t *)(XIP_BASE + addr);
    for(uint32_t i = 0; i < count / 4; i++)
        p[i] = 0xffffffffu;
}
void rom_flash_range_program(uint32_t addr, const uint8_t *data, uint32_t count)
{
    volatile uint8_t *p = (volatile uint8_t *)(XIP_BASE + addr);
    for(uint32_t i = 0; i < count; i++)
        p[i] &= data[i];
}
void rom_reset_usb_boot(uint32_t gpio_mask, uint32_t disable_mask)
{
    (void)gpio_mask; (void)disable_mask;
    bootsel_wait();
}
void rom_debug_trampoline(void) {}

/* ---- soft float (single) ---- */

static int32_t clamp_i32(double v) { return v >= 2147483647.0 ? 0x7fffffff : v <= -2147483648.0 ? (int32_t)0x80000000 : (int32_t)v; }
static uint32_t clamp_u32(double v) { return v >= 4294967295.0 ? 0xffffffffu : v <= 0 ? 0 : (uint32_t)v; }
static int64_t clamp_i64(double v) { return v >= 9223372036854775807.0 ? INT64_MAX : v <= -9223372036854775808.0 ? INT64_MIN : (int64_t)v; }
static uint64_t clamp_u64(double v) { return v >= 18446744073709551615.0 ? UINT64_MAX : v <= 0 ? 0 : (uint64_t)v; }

float rom_fadd(float a, float b) { return a + b; }
float rom_fsub(float a, float b) { return a - b; }
float rom_fmul(float a, float b) { return a * b; }
float rom_fdiv(float a, float b) { return a / b; }
int rom_fcmp(float a, float b) { return a < b ? -1 : a > b ? 1 : a == b ? 0 : 1; }
float rom_fsqrt(float a) { return sqrtf(a); }
/* float -> integer conversions round towards -infinity and saturate */
int32_t rom_float2int(float a) { return isnan(a) ? 0 : clamp_i32(floor((double)a)); }
int32_t rom_float2fix(float a, int n) { return isnan(a) ? 0 : clamp_i32(floor(ldexp((double)a, n))); }
uint32_t rom_float2uint(float a) { return isnan(a) ? 0 : clamp_u32(floor((double)a)); }
uint32_t rom_float2ufix(float a, int n) { return isnan(a) ? 0 : clamp_u32(floor(ldexp((double)a, n))); }
float rom_int2float(int32_t i) { return (float)i; }
float rom_fix2float(int32_t i, int n) { return (float)ldexp((double)i, -n); }
float rom_uint2float(uint32_t i) { return (float)i; }
float rom_ufix2float(uint32_t i, int n) { return (float)ldexp((double)i, -n); }
float rom_fcos(float a) { return cosf(a); }
float rom_fsin(float a) { return sinf(a); }
float rom_ftan(float a) { return tanf(a); }
uint64_t rom_fsincos(float a)
{
    union { float f; uint32_t u; } s = {sinf(a)}, c = {cosf(a)};
    return (uint64_t)c.u << 32 | s.u;
}
float rom_fexp(float a) { return (float)exp((double)a); }
float rom_fln(float a) { return (float)log((double)a); }
float rom_fatan2(float y, float x) { return atan2f(y, x); }
float rom_int642float(int64_t i) { return (float)i; }
float rom_fix642float(int64_t i, int n) { return (float)ldexp((double)i, -n); }
float rom_uint642float(uint64_t i) { return (float)i; }
float rom_ufix642float(uint64_t i, int n) { return (float)ldexp((double)i, -n); }
int64_t rom_float2int64(float a) { return isnan(a) ? 0 : clamp_i64(floor((double)a)); }
int64_t rom_float2fix64(float a, int n) { return isnan(a) ? 0 : clamp_i64(floor(ldexp((double)a, n))); }
uint64_t rom_float2uint64(float a) { return isnan(a) ? 0 : clamp_u64(floor((double)a)); }
uint64_t rom_float2ufix64(float a, int n) { return isnan(a) ? 0 : clamp_u64(floor(ldexp((double)a, n))); }
double rom_float2double(float a) { return a; }

/* ---- soft double ---- */

double rom_dadd(double a, double b) { return a + b; }
double rom_dsub(double a, double b) { return a - b; }
double rom_dmul(double a, double b) { return a * b; }
double rom_ddiv(double a, double b) { return a / b; }
int rom_dcmp(double a, double b) { return a < b ? -1 : a > b ? 1 : a == b ? 0 : 1; }
double rom_dsqrt(double a) { return sqrt(a); }
int32_t rom_double2int(double a) { return isnan(a) ? 0 : clamp_i32(floor(a)); }
int32_t rom_double2fix(double a, int n) { return isnan(a) ? 0 : clamp_i32(floor(ldexp(a, n))); }
uint32_t rom_double2uint(double a) { return isnan(a) ? 0 : clamp_u32(floor(a)); }
uint32_t rom_double2ufix(double a, int n) { return isnan(a) ? 0 : clamp_u32(floor(ldexp(a, n))); }
double rom_int2double(int32_t i) { return i; }
double rom_fix2double(int32_t i, int n) { return ldexp((double)i, -n); }
double rom_uint2double(uint32_t i) { return i; }
double rom_ufix2double(uint32_t i, int n) { return ldexp((double)i, -n); }
double rom_dcos(double a) { return cos(a); }
double rom_dsin(double a) { return sin(a); }
double rom_dtan(double a) { return tan(a); }
void dsincos_c(double a, double *out) { out[0] = sin(a); out[1] = cos(a); }
double rom_dexp(double a) { return exp(a); }
double rom_dln(double a) { return log(a); }
double rom_datan2(double y, double x) { return atan2(y, x); }
double rom_int642double(int64_t i) { return (double)i; }
double rom_fix642double(int64_t i, int n) { return ldexp((double)i, -n); }
double rom_uint642double(uint64_t i) { return (double)i; }
double rom_ufix642double(uint64_t i, int n) { return ldexp((double)i, -n); }
int64_t rom_double2int64(double a) { return isnan(a) ? 0 : clamp_i64(floor(a)); }
int64_t rom_double2fix64(double a, int n) { return isnan(a) ? 0 : clamp_i64(floor(ldexp(a, n))); }
uint64_t rom_double2uint64(double a) { return isnan(a) ? 0 : clamp_u64(floor(a)); }
uint64_t rom_double2ufix64(double a, int n) { return isnan(a) ? 0 : clamp_u64(floor(ldexp(a, n))); }
float rom_double2float(double a) { return (float)a; }

/* errno target for libm: a write-ignored word (the ROM has no RAM of its own) */
int *__errno(void) { return (int *)0x4006fffc; }

extern void rom_fcmp_flags(void), rom_dcmp_flags(void), rom_dsincos(void);

/* the tables: the byte two before each soft-float table holds its length in words */
#define F(f) (uint32_t)(f)
struct ftable { uint16_t count, pad; uint32_t f[32]; };
const struct ftable rom_sf_table = {32, 0, {
    F(rom_fadd), F(rom_fsub), F(rom_fmul), F(rom_fdiv), F(rom_fcmp), F(rom_fcmp_flags), F(rom_fsqrt),
    F(rom_float2int), F(rom_float2fix), F(rom_float2uint), F(rom_float2ufix), F(rom_int2float), F(rom_fix2float),
    F(rom_uint2float), F(rom_ufix2float), F(rom_fcos), F(rom_fsin), F(rom_ftan), F(rom_fsincos), F(rom_fexp),
    F(rom_fln), F(rom_fcmp), F(rom_fatan2), F(rom_int642float), F(rom_fix642float), F(rom_uint642float),
    F(rom_ufix642float), F(rom_float2int64), F(rom_float2fix64), F(rom_float2uint64), F(rom_float2ufix64),
    F(rom_float2double)}};
const struct ftable rom_sd_table = {32, 0, {
    F(rom_dadd), F(rom_dsub), F(rom_dmul), F(rom_ddiv), F(rom_dcmp), F(rom_dcmp_flags), F(rom_dsqrt),
    F(rom_double2int), F(rom_double2fix), F(rom_double2uint), F(rom_double2ufix), F(rom_int2double),
    F(rom_fix2double), F(rom_uint2double), F(rom_ufix2double), F(rom_dcos), F(rom_dsin), F(rom_dtan),
    F(rom_dsincos), F(rom_dexp), F(rom_dln), F(rom_dcmp), F(rom_datan2), F(rom_int642double),
    F(rom_fix642double), F(rom_uint642double), F(rom_ufix642double), F(rom_double2int64), F(rom_double2fix64),
    F(rom_double2uint64), F(rom_double2ufix64), F(rom_double2float)}};

const char rom_copyright[] = "RP2040 behavioural boot ROM for Renode";
const uint32_t rom_git_revision = 0;

void *rom_table_lookup(const uint16_t *table, uint32_t code)
{
    for(; *table; table += 2)
        if(*table == code)
            return (void *)(uint32_t)table[1];
    return 0;
}
