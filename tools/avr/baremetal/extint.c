/* External interrupt: INT0 (classic: falling edge; AVRxt: PD2, or PA2 on tinyAVR, falling edge) counts the edges the runner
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
ISR(EXT_VECT)
{
    EXT_PORT.INTFLAGS = EXT_PIN_bm;
    edges++;
}
#else
#if defined(EXT_INT0_vect)     /* ATtiny84A headers */
#define INT0_ISR_VECT EXT_INT0_vect
#else
#define INT0_ISR_VECT INT0_vect
#endif
ISR(INT0_ISR_VECT)
{
    edges++;
}
#endif

int main(void)
{
    clock_init();
#if defined(FAMILY_XT)
    EXT_PORT.EXT_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_FALLING_gc;
#else
#if defined(FAMILY_TINY)
#define GLUE2(a, b) a##b
#define GLUE(a, b) GLUE2(a, b)
#if defined(EICRA)
    EICRA = _BV(ISC01);
    EIMSK = _BV(INT0);
#else
    MCUCR |= _BV(ISC01);
    GIMSK = _BV(INT0);
#endif
#if defined(PUEB)           /* pull-ups have their own register */
    GLUE(PUE, EXTINT_PORT) |= _BV(EXTINT_BIT);
#else
    GLUE(PORT, EXTINT_PORT) |= _BV(EXTINT_BIT);
#endif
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
#endif
    sei();
    for(;;) {
#if defined(FAMILY_XT)
        pullup = (EXT_PORT.IN & EXT_PIN_bm) ? 1 : 0;
#elif defined(FAMILY_TINY)
        pullup = (GLUE(PIN, EXTINT_PORT) & _BV(EXTINT_BIT)) ? 1 : 0;
#elif defined(__AVR_ATmega32U4__) || defined(__AVR_ATmega2560__) || defined(__AVR_ATmega1280__)
        pullup = (PIND & _BV(PD0)) ? 1 : 0;
#else
        pullup = (PIND & _BV(PD2)) ? 1 : 0;
#endif
    }
}
