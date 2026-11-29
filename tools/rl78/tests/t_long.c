/* expect: 105 - the checksum is a host build's; GDB's simulator gets the MDU division wrong (sign-extended operands) */
#include "common.h"
volatile int32_t a[] = { 1, -1, 123456789, -987654321, 0x7fffffff, (int32_t)0x80000000, 65536, 77 };
volatile int64_t b[] = { 1, -3, 0x123456789abcLL, -0x7654321fedcbaLL };
int main(void)
{
    uint32_t h = 2166136261u;
    for(int i = 0; i < 8; i++)
        for(int j = 0; j < 8; j++) {
            int32_t x = a[i], y = a[j] == 0 ? 7 : a[j];
            h = mix(h, (uint32_t)(x * y));
            if(!(x == (int32_t)0x80000000 && y == -1)) {
                h = mix(h, (uint32_t)(x / y));
                h = mix(h, (uint32_t)(x % y));
            }
            h = mix(h, (uint32_t)x / (uint32_t)y ^ ((uint32_t)x >> (j * 3)));
            h = mix(h, (uint32_t)(x << (i * 4 % 31)));
        }
    for(int i = 0; i < 4; i++)
        for(int j = 0; j < 4; j++) {
            int64_t x = b[i], y = b[j];
            int64_t r = x * y + x / y - (x % y) + (x >> (j * 9));
            h = mix(h, (uint32_t)r);
            h = mix(h, (uint32_t)(r >> 32));
        }
    return fold(h);
}
