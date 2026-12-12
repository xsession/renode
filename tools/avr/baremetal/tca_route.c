/* TCA0's WO0 follows PORTMUX: a half-scale PWM appears on the default pin, moves to the alternative pin with the route
 * bits, and leaves the first pin low (its PORT output).
 * families: xt
 * run: 0.05
 * expect: first = 1
 * expect: second = 2
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

#if defined(PORTMUX_TCA0_gm)            /* megaAVR 0-series: port A to port C */
#define PORT_A PORTA
#define MASK_A PIN0_bm
#define PORT_B PORTC
#define MASK_B PIN0_bm
#define ROUTE() (PORTMUX.TCAROUTEA = PORTMUX_TCA0_PORTC_gc)
#elif defined(PORTMUX_TCA00_bm) && defined(PORTMUX_TCAROUTEA)   /* tinyAVR 2-series */
#define PORT_A PORTB
#define MASK_A PIN0_bm
#define PORT_B PORTB
#define MASK_B PIN3_bm
#define ROUTE() (PORTMUX.TCAROUTEA = PORTMUX_TCA00_bm)
#elif defined(PORTB_DIR) && defined(PORTMUX_TCA00_bm)           /* tinyAVR 0/1-series with port B */
#define PORT_A PORTB
#define MASK_A PIN0_bm
#define PORT_B PORTB
#define MASK_B PIN3_bm
#define ROUTE() (PORTMUX.CTRLC = PORTMUX_TCA00_bm)
#else                                                           /* 8 pins */
#define PORT_A PORTA
#define MASK_A PIN3_bm
#define PORT_B PORTA
#define MASK_B PIN7_bm
#define ROUTE() (PORTMUX.CTRLC = PORTMUX_TCA00_bm)
#endif

volatile uint8_t first, second;

/* bit 0: the first pin moves, bit 1: the second pin moves */
static uint8_t moving(void)
{
    uint16_t a = 0, b = 0;
    for(uint16_t i = 0; i < 2000; i++) {
        a += (PORT_A.IN & MASK_A) ? 1 : 0;
        b += (PORT_B.IN & MASK_B) ? 1 : 0;
    }
    return (a > 500 && a < 1500 ? 1 : 0) | (b > 500 && b < 1500 ? 2 : 0) | (a == 2000 ? 4 : 0) | (b == 2000 ? 8 : 0);
}

int main(void)
{
    clock_init();
    PORT_A.DIRSET = MASK_A;
    PORT_B.DIRSET = MASK_B;
    TCA0.SINGLE.PER = 99;
    TCA0.SINGLE.CMP0 = 50;
    TCA0.SINGLE.CTRLB = TCA_SINGLE_CMP0EN_bm | TCA_SINGLE_WGMODE_SINGLESLOPE_gc;
    TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV1_gc | TCA_SINGLE_ENABLE_bm;
    first = moving();
    ROUTE();
    second = moving();
    for(;;) { }
}
