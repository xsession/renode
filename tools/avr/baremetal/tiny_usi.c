/* USI in three-wire mode with software clock strobes: DI high gives 0xFF, DI low 0x00; 16 clock edges overflow the
 * counter; DO follows the shifted bits (0xA5 read back through the port pin).
 * parts: attiny85 attiny84a attiny861 attiny2313a attiny1634
 * run: 0.002
 * monitor: {usidi} SetInput {usidibit} false
 * run: 0.005
 * expect: first = 0xFF
 * expect: second = 0
 * expect: sent = 0xA5
 * expect: edges = 16
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

#if defined(__AVR_ATtiny85__)                   /* USCK PB2, DO PB1, DI PB0 */
#define U_PORT PORTB
#define U_DDR DDRB
#define U_PIN PINB
#define U_SCK 2
#define U_DO 1
#define U_DI 0
#elif defined(__AVR_ATtiny861__)
#define U_PORT PORTB
#define U_DDR DDRB
#define U_PIN PINB
#define U_SCK 2
#define U_DO 1
#define U_DI 0
#elif defined(__AVR_ATtiny84A__)                /* USCK PA4, DO PA5, DI PA6 */
#define U_PORT PORTA
#define U_DDR DDRA
#define U_PIN PINA
#define U_SCK 4
#define U_DO 5
#define U_DI 6
#elif defined(__AVR_ATtiny2313A__)              /* USCK PB7, DO PB6, DI PB5 */
#define U_PORT PORTB
#define U_DDR DDRB
#define U_PIN PINB
#define U_SCK 7
#define U_DO 6
#define U_DI 5
#else                                           /* ATtiny1634: USCK PC1, DO PB2, DI PB1 */
#define U_PORT PORTB
#define U_DDR DDRB
#define U_PIN PINB
#define U_DO 2
#define U_DI 1
#endif

volatile uint8_t first, second, sent, edges;

static uint8_t transfer(uint8_t v, uint8_t *out)
{
    uint8_t n = 0, o = 0;
    USIDR = v;
    USISR = _BV(USIOIF);
    while(!(USISR & _BV(USIOIF))) {
        if(!(n & 1)) {
            o = (o << 1) | ((U_PIN >> U_DO) & 1);           /* DO before the rising edge */
        }
        USICR = _BV(USIWM0) | _BV(USICS1) | _BV(USICLK) | _BV(USITC);
        n++;
    }
    edges = n;
    *out = o;
    return USIDR;
}

int main(void)
{
    uint8_t o;
    clock_init();
#if defined(__AVR_ATtiny1634__)
    DDRC |= _BV(1);
    PUEB |= _BV(U_DI);
#else
    U_DDR |= _BV(U_SCK);
    U_PORT |= _BV(U_DI);                                    /* pull-up */
#endif
    U_DDR |= _BV(U_DO);
    USICR = _BV(USIWM0) | _BV(USICS1);
    first = transfer(0xA5, &o);
    sent = o;
    _delay_ms(4);
    second = transfer(0x3C, &o);
    for(;;) { }
}
