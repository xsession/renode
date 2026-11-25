/*
 * Integer CPU tests: 16/32/64-bit arithmetic, division (RTS SUBCU/SUBCUL loops), shifts,
 * comparisons, switch tables, recursion, function pointers, multiply-accumulate loops,
 * memory copies and a software CRC. Inputs are volatile so nothing folds at compile time.
 */
#include <string.h>
#include "test.h"

static volatile int16_t vi16[8] = { 1234, -5678, 32767, -32768, 7, -3, 0, 100 };
static volatile uint16_t vu16[8] = { 0xFFFF, 0x8000, 0x1234, 0xABCD, 3, 0, 65000, 17 };
static volatile int32_t vi32[8] = { 123456789L, -987654321L, 0x7FFFFFFFL, (int32_t)0x80000000UL, 12345L, -7L, 0L, 99999L };
static volatile uint32_t vu32[8] = { 0xFFFFFFFFUL, 0x80000000UL, 0x12345678UL, 0xDEADBEEFUL, 3UL, 1UL, 4000000000UL, 65536UL };
static volatile int64_t vi64[4] = { 1234567890123LL, -987654321987LL, 0x7FFFFFFFFFFFFFFFLL, -5LL };
static volatile uint64_t vu64[4] = { 0xFFFFFFFFFFFFFFFFULL, 0x123456789ABCDEF0ULL, 3ULL, 10000000000000000000ULL };

static uint32_t mix(uint32_t h, uint32_t v)
{
    h ^= v + 0x9E3779B9UL + (h << 6) + (h >> 2);
    return h;
}

static uint32_t t_add16(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 8; i++) {
        for(int j = 0; j < 8; j++) {
            uint16_t a = vu16[i], b = vu16[j];
            uint16_t s = (uint16_t)(a + b), d = (uint16_t)(a - b), m = (uint16_t)((uint32_t)a * b);
            int16_t x = vi16[i], y = vi16[j];
            int16_t sx = (int16_t)(uint16_t)((uint16_t)x + (uint16_t)y);
            h = mix(h, s);
            h = mix(h, d);
            h = mix(h, m);
            h = mix(h, (uint16_t)sx);
            h = mix(h, (uint32_t)(x < y) | ((uint32_t)(a < b) << 1) | ((uint32_t)(x == y) << 2));
        }
    }
    return h;
}

static uint32_t t_div16(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 8; i++) {
        for(int j = 0; j < 8; j++) {
            int16_t x = vi16[i], y = vi16[j];
            uint16_t a = vu16[i], b = vu16[j];
            if(y != 0 && !(x == -32768 && y == -1)) {
                h = mix(h, (uint16_t)(x / y));
                h = mix(h, (uint16_t)(x % y));
            }
            if(b != 0) {
                h = mix(h, (uint16_t)(a / b));
                h = mix(h, (uint16_t)(a % b));
            }
        }
    }
    return h;
}

static uint32_t t_arith32(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 8; i++) {
        for(int j = 0; j < 8; j++) {
            uint32_t a = vu32[i], b = vu32[j];
            int32_t x = vi32[i], y = vi32[j];
            h = mix(h, a + b);
            h = mix(h, a - b);
            h = mix(h, a * b);
            h = mix(h, (uint32_t)((uint32_t)x * (uint32_t)y));
            h = mix(h, (uint32_t)(x < y) | ((uint32_t)(a < b) << 1) | ((uint32_t)(a >= b) << 2) | ((uint32_t)(x >= y) << 3));
            h = mix(h, a & b);
            h = mix(h, a | b);
            h = mix(h, a ^ ~b);
        }
    }
    return h;
}

static uint32_t t_div32(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 8; i++) {
        for(int j = 0; j < 8; j++) {
            int32_t x = vi32[i], y = vi32[j];
            uint32_t a = vu32[i], b = vu32[j];
            if(y != 0 && !(x == (int32_t)0x80000000UL && y == -1)) {
                h = mix(h, (uint32_t)(x / y));
                h = mix(h, (uint32_t)(x % y));
            }
            if(b != 0) {
                h = mix(h, a / b);
                h = mix(h, a % b);
            }
        }
    }
    return h;
}

static uint32_t t_mul64(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 8; i++) {
        for(int j = 0; j < 8; j++) {
            int64_t p = (int64_t)vi32[i] * (int64_t)vi32[j];
            uint64_t q = (uint64_t)vu32[i] * (uint64_t)vu32[j];
            h = mix(h, (uint32_t)p);
            h = mix(h, (uint32_t)(p >> 32));
            h = mix(h, (uint32_t)q);
            h = mix(h, (uint32_t)(q >> 32));
        }
    }
    return h;
}

static uint32_t t_arith64(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 4; i++) {
        for(int j = 0; j < 4; j++) {
            int64_t x = vi64[i], y = vi64[j];
            uint64_t a = vu64[i], b = vu64[j];
            uint64_t r[6];
            r[0] = a + b;
            r[1] = a - b;
            r[2] = a * b;
            r[3] = b ? a / b : 0;
            r[4] = b ? a % b : 0;
            r[5] = (y != 0 && !(y == -1 && x == (int64_t)0x8000000000000000ULL)) ? (uint64_t)(x / y) : 0;
            for(int k = 0; k < 6; k++) {
                h = mix(h, (uint32_t)r[k]);
                h = mix(h, (uint32_t)(r[k] >> 32));
            }
            h = mix(h, (uint32_t)(x < y) | ((uint32_t)(a < b) << 1));
        }
    }
    return h;
}

static uint32_t t_shift(void)
{
    uint32_t h = 0;
    for(int n = 0; n < 16; n++) {
        for(int i = 0; i < 8; i++) {
            h = mix(h, (uint16_t)(vu16[i] << n));
            h = mix(h, (uint16_t)(vu16[i] >> n));
            h = mix(h, (uint16_t)(vi16[i] >> n));
        }
    }
    for(int n = 0; n < 32; n++) {
        for(int i = 0; i < 8; i++) {
            h = mix(h, vu32[i] << n);
            h = mix(h, vu32[i] >> n);
            h = mix(h, (uint32_t)(vi32[i] >> n));
            h = mix(h, (vu32[i] << n) | (vu32[i] >> ((32 - n) & 31)));
        }
    }
    for(int n = 0; n < 64; n += 3) {
        for(int i = 0; i < 4; i++) {
            uint64_t l = vu64[i] << n, r = vu64[i] >> n;
            int64_t a = vi64[i] >> n;
            h = mix(h, (uint32_t)l ^ (uint32_t)(l >> 32));
            h = mix(h, (uint32_t)r ^ (uint32_t)(r >> 32));
            h = mix(h, (uint32_t)a ^ (uint32_t)((uint64_t)a >> 32));
        }
    }
    return h;
}

static int32_t sw(int32_t k, int32_t v)
{
    switch(k) {
    case 0: return v + 1;
    case 1: return v * 3;
    case 2: return v - 100;
    case 3: return v ^ 0x5A5A;
    case 4: return v << 2;
    case 5: return -v;
    case 6: return v / 7;
    case 7: return v % 13;
    case 9: return 42;
    case 11: return v & 0xFF;
    default: return k * 1000;
    }
}

static uint32_t fib(uint32_t n)
{
    return n < 2 ? n : fib(n - 1) + fib(n - 2);
}

static int32_t op_add(int32_t a, int32_t b) { return a + b; }
static int32_t op_sub(int32_t a, int32_t b) { return a - b; }
static int32_t op_mul(int32_t a, int32_t b) { return a * b; }
static int32_t (*const ops[3])(int32_t, int32_t) = { op_add, op_sub, op_mul };

static uint32_t t_control(void)
{
    uint32_t h = 0;
    for(int32_t k = -2; k < 14; k++) {
        h = mix(h, (uint32_t)sw(k, vi32[(uint16_t)k & 7]));
    }
    h = mix(h, fib(18));
    for(int i = 0; i < 8; i++) {
        h = mix(h, (uint32_t)ops[i % 3](vi32[i], vi32[(i + 3) & 7]));
    }
    return h;
}

static int16_t xs[64], ys[64];

static uint32_t t_mac(void)
{
    uint32_t h = 0;
    int32_t acc = 0;
    int64_t acc64 = 0;
    for(int i = 0; i < 64; i++) {
        xs[i] = (int16_t)(vi16[i & 7] + i * 37);
        ys[i] = (int16_t)(vi16[(i + 3) & 7] - i * 11);
    }
    for(int i = 0; i < 64; i++) {
        acc += (int32_t)xs[i] * ys[i];
        acc64 += (int64_t)((int32_t)xs[i] * 65536L) * ys[i];
    }
    h = mix(h, (uint32_t)acc);
    h = mix(h, (uint32_t)acc64);
    h = mix(h, (uint32_t)(acc64 >> 32));
    int16_t mx = -32768, mn = 32767;
    for(int i = 0; i < 64; i++) {
        mx = xs[i] > mx ? xs[i] : mx;
        mn = ys[i] < mn ? ys[i] : mn;
    }
    h = mix(h, (uint16_t)mx);
    h = mix(h, (uint16_t)mn);
    return h;
}

struct rec {
    int16_t a;
    int32_t b;
    uint16_t c[5];
    int64_t d;
};

static uint32_t t_memory(void)
{
    struct rec r1, r2;
    uint16_t buf[40], buf2[40];
    uint32_t h = 0;
    r1.a = vi16[1];
    r1.b = vi32[2];
    for(int i = 0; i < 5; i++) {
        r1.c[i] = (uint16_t)(vu16[i] ^ i);
    }
    r1.d = vi64[1];
    r2 = r1;
    h = mix(h, (uint16_t)r2.a);
    h = mix(h, (uint32_t)r2.b);
    h = mix(h, r2.c[4]);
    h = mix(h, (uint32_t)r2.d);
    for(int i = 0; i < 40; i++) {
        buf[i] = (uint16_t)(i * 1103 + 7);
    }
    memcpy(buf2, buf, sizeof(buf));
    memset(buf + 10, 0, 10 * sizeof(uint16_t));
    memmove(buf + 1, buf, 20 * sizeof(uint16_t));
    for(int i = 0; i < 40; i++) {
        h = mix(h, buf[i] + (uint32_t)buf2[39 - i] * 3);
    }
    h = mix(h, (uint32_t)memcmp(buf, buf2, sizeof(buf)) != 0);
    return h;
}

static uint32_t t_crc(void)
{
    uint16_t crc = 0xFFFF;
    uint32_t crc32 = 0xFFFFFFFFUL;
    for(int i = 0; i < 64; i++) {
        uint16_t byte = (uint16_t)((vu16[i & 7] >> (i & 8)) & 0xFF);
        crc ^= (uint16_t)(byte << 8);
        for(int k = 0; k < 8; k++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
        crc32 ^= byte;
        for(int k = 0; k < 8; k++) {
            crc32 = (crc32 & 1) ? (crc32 >> 1) ^ 0xEDB88320UL : crc32 >> 1;
        }
    }
    return ((uint32_t)crc << 16) ^ ~crc32;
}

static uint32_t t_sort(void)
{
    int32_t a[48];
    uint32_t h = 0;
    for(int i = 0; i < 48; i++) {
        a[i] = vi32[i & 7] ^ (int32_t)(uint32_t)((uint32_t)i * 2654435761UL);
    }
    for(int i = 1; i < 48; i++) {
        int32_t v = a[i];
        int j = i - 1;
        while(j >= 0 && a[j] > v) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = v;
    }
    for(int i = 0; i < 48; i++) {
        h = mix(h, (uint32_t)a[i]);
    }
    return h;
}

static uint32_t t_misc(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 8; i++) {
        int32_t x = vi32[i];
        int16_t y = vi16[i];
        h = mix(h, (uint32_t)(x < 0 ? -(uint32_t)x : (uint32_t)x));
        h = mix(h, (uint16_t)(y < 0 ? (uint16_t)-(uint16_t)y : (uint16_t)y));
        h = mix(h, (uint32_t)(int32_t)y);              /* sign extension */
        h = mix(h, (uint32_t)(uint16_t)x);              /* truncation */
        h = mix(h, (uint32_t)(int32_t)(int16_t)(x >> 7));
        uint32_t c = 0, v = (uint32_t)x;
        while(v) {
            c += v & 1;
            v >>= 1;
        }
        h = mix(h, c);
        h = mix(h, (uint32_t)(x > 1000 && y < 50) | ((uint32_t)(x == 0 || y == 7) << 1));
    }
    return h;
}

const test_fn tests[] = { t_add16, t_div16, t_arith32, t_div32, t_mul64, t_arith64, t_shift, t_control,
                          t_mac, t_memory, t_crc, t_sort, t_misc };
const char *const test_names[] = { "add16", "div16", "arith32", "div32", "mul64", "arith64", "shift", "control",
                                   "mac", "memory", "crc", "sort", "misc" };
const int test_count = sizeof(tests) / sizeof(tests[0]);
