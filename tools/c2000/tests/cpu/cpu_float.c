/*
 * Floating-point CPU tests: float (FPU32 instructions and the RTS division/sqrt built on
 * EINVF32/EISQRTF32) and double (64-bit, software emulation in the RTS, which exercises
 * the integer instructions). Results are hashed bit patterns.
 */
#include <math.h>
#include "test.h"

static volatile float vf[10] = { 1.5f, -2.25f, 3.14159265f, 1e-3f, -1e6f, 123456.789f, 0.0f, 7.0f, -0.5f, 65535.0f };
static volatile double vd[6] = { 1.5, -2.25, 3.141592653589793, 1e-30, 6.02214076e23, -0.1 };
static volatile int32_t vi[6] = { 7, -13, 100000, -2147483647L, 65537, 0 };

static uint32_t fbits(float f)
{
    union { float f; uint32_t u; } c;
    c.f = f;
    return c.u;
}

static uint32_t mix(uint32_t h, uint32_t v)
{
    return h ^ (v + 0x9E3779B9UL + (h << 6) + (h >> 2));
}

static uint32_t t_fbasic(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 10; i++) {
        for(int j = 0; j < 10; j++) {
            float a = vf[i], b = vf[j];
            h = mix(h, fbits(a + b));
            h = mix(h, fbits(a - b));
            h = mix(h, fbits(a * b));
            h = mix(h, (uint32_t)(a < b) | ((uint32_t)(a == b) << 1) | ((uint32_t)(a >= b) << 2));
            h = mix(h, fbits(a > b ? a : b));
        }
    }
    return h;
}

static uint32_t t_fdiv(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 10; i++) {
        for(int j = 0; j < 10; j++) {
            float a = vf[i], b = vf[j];
            if(b != 0.0f) {
                h += check_f32(a / b, 1);           /* RTS division: truncating rounding */
            }
        }
        if(vf[i] >= 0.0f) {
            h += check_f32(sqrtf(vf[i]), 1);
        }
    }
    return h;
}

static uint32_t t_fconv(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 10; i++) {
        float a = vf[i];
        if(a > -2147483648.0f && a < 2147483647.0f) {
            h = mix(h, (uint32_t)(int32_t)a);
        }
        if(a >= 0.0f && a < 65536.0f) {
            h = mix(h, (uint16_t)a);
        }
        if(a > -32768.0f && a < 32768.0f) {
            h = mix(h, (uint16_t)(int16_t)a);
        }
    }
    for(int i = 0; i < 6; i++) {
        h = mix(h, fbits((float)vi[i]));
        h = mix(h, fbits((float)(uint32_t)vi[i]));
        h = mix(h, fbits((float)(int16_t)vi[i]));
    }
    return h;
}

static uint32_t t_fpoly(void)
{
    float x = 0.0f, acc = 0.0f;
    uint32_t h = 0;
    for(int i = 0; i < 50; i++) {
        x = (float)i * 0.1f;
        acc = acc * 0.999f + x * x * 0.5f - x * 0.25f + 1.0f;
        h = mix(h, fbits(acc));
    }
    float m[4] = { vf[0], vf[1], vf[2], vf[7] };
    float v[2] = { vf[3], vf[8] };
    h = mix(h, fbits(m[0] * v[0] + m[1] * v[1]));
    h = mix(h, fbits(m[2] * v[0] + m[3] * v[1]));
    return h;
}

static uint32_t t_dbasic(void)
{
    uint32_t h = 0;
    for(int i = 0; i < 6; i++) {
        for(int j = 0; j < 6; j++) {
            double a = vd[i], b = vd[j];
            h += check_f64(a + b, 1);
            h += check_f64(a - b, 1);
            h += check_f64(a * b, 1);
            h += check_f64(a / b, 1);
            h += (uint32_t)(a < b) != (uint32_t)(vd[i] < vd[j]) ? 1000 : 0;
        }
        if(vd[i] > -2.0e9 && vd[i] < 2.0e9) {
            h += check_f32((float)(int32_t)vd[i], 0);
        }
        h += check_f32((float)vd[i], 1);
        h += check_f64((double)vf[i], 0);
        h += check_f64((double)vi[i], 0);
    }
    return h;
}

const test_fn tests[] = { t_fbasic, t_fdiv, t_fconv, t_fpoly, t_dbasic };
const char *const test_names[] = { "fbasic", "fdiv", "fconv", "fpoly", "dbasic" };
const int test_count = sizeof(tests) / sizeof(tests[0]);
