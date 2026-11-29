/* expect: 239 - libgcc's RL78 float code rounds with one guard bit, half up (not IEEE); worked by hand for 1.5f - 0.001f */
#include "common.h"
volatile float f[] = { 1.5f, -2.25f, 3.14159f, 1e-3f, 12345.678f, -0.0f };
volatile float d[] = { 2.5f, -1e10f, 0.333333333f };   /* RL78 GCC: double is 32 bits */
int main(void)
{
    uint32_t h = 2166136261u;
    for(int i = 0; i < 6; i++)
        for(int j = 0; j < 6; j++) {
            float x = f[i], y = f[j] == 0.0f ? 1.0f : f[j];
            float r = x * y + x / y - (x - y);
            union { float f; uint32_t u; } u = { r };
            h = mix(h, u.u);
            h = mix(h, (uint32_t)(int32_t)(x * 100.0f));
            h = mix(h, (x < y) | (x == y) << 1);
        }
    for(int i = 0; i < 3; i++) {
        float r = d[i] * d[(i + 1) % 3] / 3.0f + d[i];
        union { float f; uint32_t u; } u = { r };
        h = mix(h, u.u);
    }
    return fold(h);
}
