/* CPU-only workload for difftest.py: integer, long, long long and float arithmetic,
 * division, shifts, compares, switch tables, function pointers, recursion,
 * PSV constant tables and string functions. No peripherals. */
#include <stdint.h>
#include <string.h>

static uint32_t seed = 12345u;
static uint16_t rnd(void) { seed = seed * 1103515245u + 12345u; return (uint16_t)(seed >> 8); }

static const int16_t table[16] = { 3, -7, 120, -32768, 32767, 1, 0, -1, 255, -256, 1000, -1000, 77, 5, -5, 9 };
volatile int32_t sink32;
volatile int16_t sink16;
volatile uint8_t sink8;
volatile float sinkf;
volatile int64_t sink64;

struct bits { unsigned a : 3; unsigned b : 5; signed c : 4; unsigned d : 4; } bf;

static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
static int16_t op_add(int16_t a, int16_t b) { return a + b; }
static int16_t op_sub(int16_t a, int16_t b) { return a - b; }
static int16_t op_mul(int16_t a, int16_t b) { return a * b; }
static int16_t op_div(int16_t a, int16_t b) { return b ? a / b : 0; }
static int16_t (*const ops[4])(int16_t, int16_t) = { op_add, op_sub, op_mul, op_div };

static int16_t classify(int16_t v)
{
    switch(v & 7) {
    case 0: return v >> 2;
    case 1: return v << 3;
    case 2: return (int16_t)((uint16_t)v >> 5);
    case 3: return -v;
    case 4: return ~v;
    case 5: return v ^ 0x5A5A;
    case 6: return v | 0x0101;
    default: return v & 0x0F0F;
    }
}

int main(void)
{
    char buf[24];
    for(int i = 0; i < 40; i++) {
        int16_t a = (int16_t)rnd(), b = (int16_t)rnd() | 1, t = table[i & 15];
        uint16_t ua = (uint16_t)a, ub = (uint16_t)b;
        sink16 = a / b; sink16 = a % b; sink16 = (int16_t)(ua / ub); sink16 = (int16_t)(ua % ub);
        sink32 = (int32_t)a * b; sink32 = (int32_t)ua * ub; sink32 = ((int32_t)a << 12) / b;
        sink32 = (int32_t)(((uint32_t)ua << 16 | ub) / (ub | 0x100));
        sink64 = (int64_t)sink32 * (a | 3); sink64 /= (b | 5);
        sink16 = (a > b) + (ua > ub) * 2 + (a < t) * 4 + (ua <= (uint16_t)t) * 8;
        sink16 = a >> (i & 15); sink16 = (int16_t)(ua >> (i & 15)); sink16 = (int16_t)(ua << (i & 15));
        sink8 = (uint8_t)(a + b); sink8 = (uint8_t)((uint8_t)a * (uint8_t)b);
        sink16 = classify(a) + ops[i & 3](a, t);
        sinkf = (float)a / (float)b + (float)t * 0.25f;
        sinkf = sinkf * sinkf - (float)i;
        bf.a = (unsigned)i; bf.b = (unsigned)a; bf.c = t; bf.d = bf.a + bf.b;
        sink16 = bf.c + bf.d;
        memset(buf, 'a' + (i % 26), sizeof buf - 1); buf[sizeof buf - 1] = 0;
        buf[i % 20] = 0;
        sink16 = (int16_t)strlen(buf);
    }
    sink16 = (int16_t)fib(12);
    for(;;) { sink16++; }
}
