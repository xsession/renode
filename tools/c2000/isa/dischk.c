/* Disassemble (w1, w2) pairs read from stdin ("%x %x" per line): prints "<words> <text>". */
#include <stdio.h>
#include "c28x_core.h"

int main(int argc, char **argv)
{
    int amode = argc > 1;
    unsigned a, b;
    char buf[256];
    c28_decoder_init();
    while(scanf("%x %x", &a, &b) == 2) {
        c28_insn d;
        int n = c28_decode((uint16_t)a, (uint16_t)b, &d);
        c28_disassemble(&d, amode, buf, sizeof(buf));
        printf("%d %s\n", n ? n : 1, buf);
    }
    return 0;
}
