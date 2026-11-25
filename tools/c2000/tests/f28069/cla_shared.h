/* Data shared by the C28x and the CLA (both compilers lay these structs out alike). */
#pragma once
#include <stdint.h>

typedef struct {
    float a, b, c;
    float arr[8];
    int32_t n;
    uint32_t u;
    float src[2];           /* MAR latency probe */
} ClaIn;

typedef struct {
    float f[8];
    int32_t i[8];
    uint32_t ticks;
    uint32_t pad;
    uint32_t pipe[12];
    float x;                /* write-then-read probe */
    float pad2;
} ClaOut;

extern ClaIn cla_in;
extern ClaOut cla_out;
