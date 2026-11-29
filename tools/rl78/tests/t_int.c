/* expect: 176 - also compared with GDB's RL78 simulator, PC by PC */
#include "common.h"
volatile int16_t a16[] = { 3, -7, 1000, -32768, 32767, 12, -1, 0 };
volatile uint8_t u8[] = { 0, 1, 127, 128, 200, 255, 17, 99 };
int main(void)
{
    uint32_t h = 2166136261u;
    for(int i = 0; i < 8; i++)
        for(int j = 0; j < 8; j++) {
            int16_t x = a16[i], y = a16[j] ? a16[j] : 3;
            h = mix(h, (uint16_t)(x + y));
            h = mix(h, (uint16_t)(x - y));
            h = mix(h, (uint16_t)(x * y));
            h = mix(h, (uint16_t)(x / y));
            h = mix(h, (uint16_t)(x % y));
            h = mix(h, (uint16_t)(x >> (j & 7)));
            h = mix(h, (uint16_t)((uint16_t)x >> (i & 15)));
            h = mix(h, (uint16_t)(x << (j & 15)));
            uint8_t p = u8[i], q = u8[j] ? u8[j] : 5;
            h = mix(h, (uint8_t)(p * q) ^ (uint8_t)(p / q) ^ (uint8_t)(p % q) << 1);
            h = mix(h, (p < q) | (x < y) << 1 | ((uint16_t)x < (uint16_t)y) << 2 | (p == q) << 3);
        }
    return fold(h);
}
