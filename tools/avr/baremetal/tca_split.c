/* TCA0 in split mode, two 8-bit PWMs at clk/64: 25 % on WO0 and 75 % on WO3, measured at the pins by software; the
 * underflow interrupt of the low half counts periods (clock / 64 / 256 per second).
 * families: xt
 * run: 0.08
 * expect: low_duty = 25 +- 2
 * expect: high_duty = 75 +- 2
 * expect: period_ok = 1
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

#if defined(PORTMUX_TCA0_gm)            /* megaAVR 0-series, default route: WO0 PA0, WO3 PA3 */
#define W0_PORT PORTA
#define W0_PIN 0
#elif defined(PORTB) && defined(PORTB_DIR)      /* tinyAVR with port B: WO0 PB0, WO3 PA3 */
#define W0_PORT PORTB
#define W0_PIN 0
#else                                   /* 8-pin tinyAVR: WO0 and WO3 share PA3: measure WO0, then WO3 */
#define W0_PORT PORTA
#define W0_PIN 3
#define SHARED 1
#endif

volatile uint8_t low_duty, high_duty, period_ok;
volatile uint16_t periods;

ISR(TCA0_LUNF_vect)
{
    TCA0.SPLIT.INTFLAGS = TCA_SPLIT_LUNF_bm;
    periods++;
}

static uint8_t measure(volatile uint8_t *in, uint8_t mask)
{
    /* whole periods: 16 of them, from underflow to underflow */
    uint16_t high = 0, all = 0, start;
    uint8_t sreg = SREG;
    sei();
    start = periods;
    while(periods == start) { }
    start = periods;
    while((uint16_t)(periods - start) < 16) {
        high += (*in & mask) ? 1 : 0;
        all++;
    }
    SREG = sreg;
    return (uint8_t)((uint32_t)high * 100 / all);
}

int main(void)
{
    clock_init();
    W0_PORT.DIRSET = 1 << W0_PIN;
    PORTA.DIRSET = PIN3_bm;
    TCA0.SPLIT.CTRLD = TCA_SPLIT_SPLITM_bm;
    TCA0.SPLIT.LPER = 255;
    TCA0.SPLIT.HPER = 255;
    TCA0.SPLIT.LCMP0 = 64;
    TCA0.SPLIT.HCMP0 = 192;
    TCA0.SPLIT.CTRLB = TCA_SPLIT_LCMP0EN_bm;
    TCA0.SPLIT.INTCTRL = TCA_SPLIT_LUNF_bm;
    TCA0.SPLIT.CTRLA = TCA_SPLIT_CLKSEL_DIV64_gc | TCA_SPLIT_ENABLE_bm;
    low_duty = measure((volatile uint8_t *)&W0_PORT.IN, 1 << W0_PIN);
    TCA0.SPLIT.CTRLB = TCA_SPLIT_HCMP0EN_bm;
    high_duty = measure((volatile uint8_t *)&PORTA.IN, PIN3_bm);

    uint16_t start = periods, n;
    sei();
    _delay_ms(10);
    cli();
    n = periods - start;
    period_ok = n + 1 >= F_CPU / 64 / 256 / 100 && n <= F_CPU / 64 / 256 / 100 + 2;
    for(;;) { }
}
