/*
 * AVR CPU check by compiled C: integer, 64-bit, float and memory operations driven by a PRNG. The same
 * source compiled for the host (with -DHOST) prints the expected output; int is 16 bits on both via int16_t.
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include <stdint.h>
#if defined(__AVR_TINY__) && !defined(ISA_SMALL)
#define ISA_SMALL 1     /* reduced core (4 KB flash at most): no 64-bit and float parts; build each
                           ISA_PART (1: 8/16-bit, 2: 32-bit, 3: memory and calls) on its own */
#endif
#include <string.h>
#ifdef HOST
#include <stdio.h>
#define OUT(c) putchar(c)
#else
#include <avr/io.h>
#include <avr/pgmspace.h>
#if defined(CONSOLE)                    /* parts without a UART: a spare register the runner prints */
#define OUT(c) (*(volatile uint8_t *)(CONSOLE) = (c))
#elif defined(UDR0)
#define OUT(c) (UDR0 = (c))
#else
#define OUT(c) (USART0.TXDATAL = (c))   /* megaAVR-0 */
#endif
#endif

static uint32_t seed = 0x12345678u;

static uint32_t rnd(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static void puts_(const char *s)
{
    while(*s) {
        OUT(*s++);
    }
}

static void hex(uint32_t v, int digits)
{
    for(int i = digits - 1; i >= 0; i--) {
        OUT("0123456789ABCDEF"[(v >> (4 * i)) & 0xF]);
    }
}

static uint32_t acc;

static void mix(uint32_t v)
{
    acc = (acc ^ v) * 0x01000193u;
}

static volatile uint8_t vbuf[64];

static int16_t rec(int16_t n)
{
    return n <= 1 ? 1 : (int16_t)(uint16_t)((uint32_t)(uint16_t)n * (uint16_t)rec(n - 1) + (uint16_t)rec(n - 2));
}

typedef int16_t (*op16)(int16_t, int16_t);
static int16_t f_add(int16_t a, int16_t b) { return (int16_t)(a + b); }
static int16_t f_sub(int16_t a, int16_t b) { return (int16_t)(a - b); }
static int16_t f_mul(int16_t a, int16_t b) { return (int16_t)(uint16_t)((uint32_t)(uint16_t)a * (uint16_t)b); }
static int16_t f_div(int16_t a, int16_t b) { return b ? (int16_t)(a / b) : 0; }
static int16_t f_mod(int16_t a, int16_t b) { return b ? (int16_t)(a % b) : 0; }
static int16_t f_shr(int16_t a, int16_t b) { return (int16_t)(a >> (b & 15)); }
static const op16 ops[] = { f_add, f_sub, f_mul, f_div, f_mod, f_shr };

int main(void)
{
#if !defined(ISA_PART) || ISA_PART == 1
    /* 8-bit */
    acc = 0x811C9DC5u;
    for(int16_t i = 0; i < 2000; i++) {
        uint32_t r = rnd();
        uint8_t a = (uint8_t)r, b = (uint8_t)(r >> 8);
        int8_t sa = (int8_t)a, sb = (int8_t)b;
        mix((uint8_t)(a + b)); mix((uint8_t)(a - b)); mix((uint16_t)((uint16_t)a * (uint16_t)b)); mix((uint16_t)(sa * sb));
        mix((uint16_t)(sa * b)); mix(b ? a / b : 0); mix(b ? a % b : 0); mix(sb ? (uint8_t)(sa / sb) : 0);
        mix(a < b); mix(sa < sb); mix(a == b); mix((uint8_t)(a << (b & 7))); mix((uint8_t)(sa >> (b & 7)));
        mix((uint8_t)((a >> 4) | (a << 4))); mix((uint8_t)~a); mix((uint8_t)-sa);
    }
    puts_("u8 "); hex(acc, 8); OUT('\n');
    /* 16-bit */
    acc = 0x811C9DC5u;
    for(int16_t i = 0; i < 2000; i++) {
        uint32_t r = rnd();
        uint16_t a = (uint16_t)r, b = (uint16_t)(r >> 16);
        int16_t sa = (int16_t)a, sb = (int16_t)b;
        mix((uint16_t)(a + b)); mix((uint16_t)(a - b)); mix((uint16_t)((uint32_t)a * b)); mix(b ? a / b : 0);
        mix(b ? a % b : 0); mix(sb && !(sa == INT16_MIN && sb == -1) ? (uint16_t)(sa / sb) : 0);
        mix(sb && !(sa == INT16_MIN && sb == -1) ? (uint16_t)(sa % sb) : 0); mix(a < b); mix(sa < sb);
        mix((uint16_t)(a << (b & 15))); mix((uint16_t)(sa >> (b & 15))); mix((uint16_t)(a >> (b & 15)));
        mix((uint16_t)ops[i % 6](sa, sb));
        mix((uint16_t)(a + 63)); mix((uint16_t)(a - 63)); /* ADIW/SBIW */
    }
    puts_("u16 "); hex(acc, 8); OUT('\n');
#endif
#if !defined(ISA_PART) || ISA_PART == 2
    /* 32-bit */
    acc = 0x811C9DC5u;
    for(int16_t i = 0; i < 1000; i++) {
        uint32_t a = rnd(), b = rnd() >> (rnd() & 31);
        int32_t sa = (int32_t)a, sb = (int32_t)b;
        mix(a + b); mix(a - b); mix(a * b); mix(b ? a / b : 0); mix(b ? a % b : 0);
        mix(sb && !(sa == INT32_MIN && sb == -1) ? (uint32_t)(sa / sb) : 0); mix(a < b); mix(sa < sb);
        mix(a << (b & 31)); mix((uint32_t)(sa >> (b & 31))); mix(a >> (b & 31));
    }
    puts_("u32 "); hex(acc, 8); OUT('\n');
#endif
#if !defined(ISA_SMALL) && !defined(ISA_PART)
    /* 64-bit */
    acc = 0x811C9DC5u;
    for(int16_t i = 0; i < 300; i++) {
        uint64_t a = ((uint64_t)rnd() << 32) | rnd(), b = (((uint64_t)rnd() << 32) | rnd()) >> (rnd() & 63);
        uint64_t m = a * b, d = b ? a / b : 0, q = b ? a % b : 0;
        int64_t sd = b && (int64_t)b != -1 ? (int64_t)a / (int64_t)b : 0;
        mix((uint32_t)m); mix((uint32_t)(m >> 32)); mix((uint32_t)d); mix((uint32_t)(d >> 32));
        mix((uint32_t)q); mix((uint32_t)(q >> 32)); mix((uint32_t)sd); mix((uint32_t)((uint64_t)sd >> 32));
    }
    puts_("u64 "); hex(acc, 8); OUT('\n');
    /* float (+ - * / and conversions are correctly rounded in avr-libc) */
    acc = 0x811C9DC5u;
    for(int16_t i = 0; i < 500; i++) {
        float a = (float)(int32_t)rnd() / 65536.0f, b = (float)(int32_t)rnd() / 1048576.0f;
        float r1 = a + b, r2 = a - b, r3 = a * b, r4 = b != 0 ? a / b : 0;
        uint32_t u;
        memcpy(&u, &r1, 4); mix(u); memcpy(&u, &r2, 4); mix(u); memcpy(&u, &r3, 4); mix(u); memcpy(&u, &r4, 4); mix(u);
        mix((uint32_t)(int32_t)a); mix(a < b);
    }
    puts_("f32 "); hex(acc, 8); OUT('\n');
#endif
#if !defined(ISA_PART) || ISA_PART == 3
    /* memory, recursion, indirect calls */
    acc = 0x811C9DC5u;
    for(uint8_t i = 0; i < 64; i++) {
        vbuf[i] = (uint8_t)(i * 7 + 3);
    }
    for(int16_t i = 0; i < 500; i++) {
        uint8_t k = (uint8_t)(rnd() & 63);
        vbuf[k] = (uint8_t)(vbuf[k] + vbuf[(k + 1) & 63] * 3);
        mix(vbuf[k]);
    }
    mix((uint16_t)rec(15));
    puts_("mem "); hex(acc, 8); OUT('\n');
#endif
    puts_("done\n");
#ifndef HOST
    __asm__ volatile("cli\n sleep");
#endif
    return 0;
}
