/* The high-speed Timer1 of the ATtiny25/45/85 and ATtiny261/461/861: 1 ms compare interrupts with OCR1C as TOP, then
 * PWM clocked by the 64 MHz PLL: 64 MHz / 64 / 256 = 3906 overflows per second, 39 in 10 ms.
 * parts: attiny85 attiny861
 * run: 0.04
 * expect: ticks = 10 +- 1
 * expect: overflows = 39 +- 1
 * expect: locked = 1
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint8_t ticks, overflows, locked;

ISR(TIMER1_COMPA_vect) { ticks++; }
ISR(TIMER1_OVF_vect) { overflows++; }

int main(void)
{
    clock_init();
    OCR1C = 124;
    OCR1A = 100;
    TIMSK = _BV(OCIE1A);
    sei();
#if defined(TCCR1B)
    TCCR1B = _BV(CS12) | _BV(CS11) | _BV(CS10);             /* clk/64 */
#else
    TCCR1 = _BV(CTC1) | _BV(CS12) | _BV(CS11) | _BV(CS10);
#endif
    _delay_ms(10);
    TIMSK = 0;

    PLLCSR = _BV(PLLE);
    _delay_us(100);
    while(!(PLLCSR & _BV(PLOCK))) { }
    locked = 1;
    PLLCSR |= _BV(PCKE);
    OCR1C = 255;
    OCR1A = 64;
#if defined(TCCR1B)
    TCCR1A = _BV(COM1A1) | _BV(PWM1A);
#else
    TCCR1 = _BV(PWM1A) | _BV(COM1A1) | _BV(CS12) | _BV(CS11) | _BV(CS10);
#endif
    TCNT1 = 0;
    TIFR = _BV(TOV1);
    TIMSK = _BV(TOIE1);
    _delay_ms(10);
    TIMSK = 0;
    for(;;) { }
}
