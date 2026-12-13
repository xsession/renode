/*
 * Trigonometric math unit (TMU type 0: F28004x, F2837xD and later). The firmware uses the
 * compiler intrinsics, the host the C library in double precision; results agree to the last bit
 * or within 1 ulp of float rounding (check_f32).
 */
#include <math.h>
#include "test.h"

#ifndef __TMS320C2000__
#define TWO_PI 6.283185307179586476925
static float __mpy2pif32(float x) { return (float)(x * TWO_PI); }
static float __div2pif32(float x) { return (float)(x / TWO_PI); }
static float __divf32(float a, float b) { return (float)((double)a / b); }
#define __sqrt(a) ((float)sqrt(a))
static float __sinpuf32(float a) { return (float)sin((a - trunc(a)) * TWO_PI); }
static float __cospuf32(float a) { return (float)cos((a - trunc(a)) * TWO_PI); }
static float __atanpuf32(float a) { return (float)(atan(a) / TWO_PI); }
#define __quadf32(r, y, x) quad(&(r), y, x)
static float quad(float *ratio, float y, float x)
{
    if(x == 0 && y == 0) { *ratio = 0; return 0; }
    if(fabs(y) <= fabs(x)) { *ratio = (float)((double)y / x); return x >= 0 ? 0 : y >= 0 ? 0.5f : -0.5f; }
    *ratio = (float)(-(double)x / y);
    return y >= 0 ? 0.25f : -0.25f;
}
#endif

static volatile float vf[12] = { 0.125f, -0.25f, 0.3333f, 1e-3f, -0.999f, 3.71f, -12.0625f, 0.5f, 0.75f, 100.1f, 0.0f, 1.0f };

#define SWEEP(name, expr) static uint32_t name(void) { \
    uint32_t bad = 0; int i; \
    for(i = 0; i < 12; i++) { float a = vf[i]; bad += check_f32(expr, 1); } return bad; }

SWEEP(t_mpy2pi, __mpy2pif32(a))
SWEEP(t_div2pi, __div2pif32(a))
SWEEP(t_sinpu, __sinpuf32(a))
SWEEP(t_cospu, __cospuf32(a))
SWEEP(t_sqrt, __sqrt(a < 0 ? -a : a))

static uint32_t t_div(void)
{
    uint32_t bad = 0;
    int i, j;
    for(i = 0; i < 12; i++) {
        for(j = 0; j < 12; j++) {
            if(vf[j] != 0.0f) {
                bad += check_f32(__divf32(vf[i], vf[j]), 1);
            }
        }
    }
    return bad;
}

/* atan2 in per unit: quadrant + atan(ratio), all four quadrants and the axes */
static uint32_t t_atan2(void)
{
    uint32_t bad = 0;
    int i, j;
    for(i = 0; i < 12; i++) {
        for(j = 0; j < 12; j++) {
            float ratio, q = __quadf32(ratio, vf[i], vf[j]);
            bad += check_f32(q, 0);
            bad += check_f32(__atanpuf32(ratio), 1);
        }
    }
    return bad;
}

const test_fn tests[] = { t_mpy2pi, t_div2pi, t_sinpu, t_cospu, t_sqrt, t_div, t_atan2 };
const char *const test_names[] = { "mpy2pi", "div2pi", "sinpu", "cospu", "sqrt", "div", "atan2" };
const int test_count = sizeof(tests) / sizeof(tests[0]);
