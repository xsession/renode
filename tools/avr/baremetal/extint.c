/* External interrupt: INT0 (classic: falling edge; 0-series: PORTD pin 2 falling edge) counts the edges the runner
 * makes on the pin; the pull-up holds it high in between.
 * run: 0.005
 * monitor: {int0port} SetInput {int0bit} false
 * run: 0.001
 * monitor: {int0port} SetInput {int0bit} true
 * run: 0.001
 * monitor: {int0port} SetInput {int0bit} false
 * run: 0.001
 * monitor: {int0port} ReleaseInput {int0bit}
 * run: 0.001
 * expect: edges = 2
 * expect: pullup = 1
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint8_t edges;
volatile uint8_t pullup;

#if defined(FAMILY_XT)
ISR(PORTD_PORT_vect)
{
    PORTD.INTFLAGS = PIN2_bm;
    edges++;
}
#else
ISR(INT0_vect)
{
    edges++;
}
#endif

int main(void)
{
    clock_init();
#if defined(FAMILY_XT)
    PORTD.PIN2CTRL = PORT_PULLUPEN_bm | PORT_ISC_FALLING_gc;
#else
#if defined(EICRA)
    EICRA = _BV(ISC01);
    EIMSK = _BV(INT0);
#else
    MCUCR = (MCUCR & ~(_BV(ISC01) | _BV(ISC00))) | _BV(ISC01);
    GICR = _BV(INT0);
#endif
#if defined(__AVR_ATmega32U4__) || defined(__AVR_ATmega2560__) || defined(__AVR_ATmega1280__)
    PORTD |= _BV(PD0);      /* INT0 on PD0 */
#else
    PORTD |= _BV(PD2);
#endif
#endif
    sei();
    for(;;) {
#if defined(FAMILY_XT)
        pullup = (PORTD.IN & PIN2_bm) ? 1 : 0;
#elif defined(__AVR_ATmega32U4__) || defined(__AVR_ATmega2560__) || defined(__AVR_ATmega1280__)
        pullup = (PIND & _BV(PD0)) ? 1 : 0;
#else
        pullup = (PIND & _BV(PD2)) ? 1 : 0;
#endif
    }
}
