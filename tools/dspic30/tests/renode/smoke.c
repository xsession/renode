/* Renode smoke test: arithmetic, PSV constants, a DSP dot product; results in RAM. */
#include <stdint.h>

static const int16_t coeff[8] = { 1000, -2000, 3000, -4000, 5000, -6000, 7000, -8000 };
volatile uint16_t result[8] __attribute__((address(0x0900)));
volatile uint16_t counter __attribute__((address(0x0920)));

static uint32_t fib(uint16_t n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

int main(void)
{
    int16_t x[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    int32_t acc = 0;
    for(int i = 0; i < 8; i++) acc += (int32_t)coeff[i] * x[i];
    uint32_t f = fib(15);
    result[0] = (uint16_t)acc;
    result[1] = (uint16_t)(acc >> 16);
    result[2] = (uint16_t)f;
    result[3] = 0xC0DE;
    for(;;) counter++;
}
