/* expect: 181 - also compared with GDB's RL78 simulator, PC by PC */
#include "common.h"
struct s { uint8_t a : 3, b : 5; uint16_t c; int32_t d; char name[6]; };
static struct s table[4] = { { 1, 2, 300, -4, "ab" }, { 7, 31, 65535, 100000, "xyzzy" }, { 0, 0, 1, 1, "" }, { 5, 9, 4096, -1, "q" } };
static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int mul(int a, int b) { return a * b; }
static int (*const ops[3])(int, int) = { add, sub, mul };
__far const char far_text[] = "far data in flash";
volatile __far uint8_t *far_ptr;
static int ack(int m, int n) { return m == 0 ? n + 1 : n == 0 ? ack(m - 1, 1) : ack(m - 1, ack(m, n - 1)); }
static int classify(int v)
{
    switch(v) {
    case 0: return 11; case 1: return 13; case 2: return 17; case 3: return 19; case 4: return 23;
    case 5: return 29; case 6: return 31; case 7: return 37; case 9: return 41; default: return -v;
    }
}
int main(void)
{
    uint32_t h = 2166136261u;
    struct s copy[4];
    for(int i = 0; i < 4; i++) {
        copy[i] = table[i];
        copy[i].b += i;
        copy[i].a ^= 5;
        h = mix(h, copy[i].a | copy[i].b << 3 | (uint32_t)copy[i].c << 8);
        h = mix(h, (uint32_t)copy[i].d);
        for(int k = 0; copy[i].name[k]; k++)
            h = mix(h, copy[i].name[k]);
    }
    for(int i = 0; i < 12; i++)
        h = mix(h, (uint32_t)ops[i % 3](i * 7, i - 3) ^ (uint32_t)classify(i));
    for(int i = 0; far_text[i]; i++)
        h = mix(h, far_text[i]);
    far_ptr = (volatile __far uint8_t *)far_text;
    h = mix(h, far_ptr[4]);
    h = mix(h, ack(2, 3));
    uint16_t bits = 0xA5C3;
    for(int i = 0; i < 16; i++) {
        bits = (bits << 1) | (bits >> 15);
        if(bits & 0x10) bits ^= 0x0101;
        h = mix(h, bits);
    }
    return fold(h);
}
