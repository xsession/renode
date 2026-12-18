/* TWI and SPI registers: a TWI START gives status 0x08, SLA+W to an address nobody answers 0x20 (NACK), STOP; an SPI
 * master transfer (no slave) completes with SPIF; Timer0 fast PWM runs on OC0A. Checks the register maps, the
 * older ATmega16/32 one in particular (the ATmega8, without OCR0A and with SS on PB2, has twi_spi8.c).
 * families: classic old
 * not-parts: atmega8
 * run: 0.005
 * expect: twi_start = 0x08
 * expect: twi_nack = 0x20
 * expect: spi_done = 1
 * expect: tcnt_moves = 1
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

#if !defined(SPCR) && defined(SPCR0)        /* ATmega324P headers name the SPI registers SPCR0 ... */
#define SPCR SPCR0
#define SPSR SPSR0
#define SPDR SPDR0
#define SPE SPE0
#define MSTR MSTR0
#define SPR0 SPR00
#define SPIF SPIF0
#endif

volatile uint8_t twi_start, twi_nack, spi_done, tcnt_moves;

int main(void)
{
    clock_init();
    TWBR = 72;                                              /* 100 kHz */
    TWCR = _BV(TWINT) | _BV(TWSTA) | _BV(TWEN);
    while(!(TWCR & _BV(TWINT))) { }
    twi_start = TWSR & 0xF8;
    TWDR = 0x50 << 1;
    TWCR = _BV(TWINT) | _BV(TWEN);
    while(!(TWCR & _BV(TWINT))) { }
    twi_nack = TWSR & 0xF8;
    TWCR = _BV(TWINT) | _BV(TWSTO) | _BV(TWEN);

    DDRB |= _BV(PB4);                                       /* SS as output keeps the master mode */
    SPCR = _BV(SPE) | _BV(MSTR) | _BV(SPR0);
    SPDR = 0x5A;
    while(!(SPSR & _BV(SPIF))) { }
    spi_done = 1;

#if defined(TCCR0A)
    TCCR0A = _BV(WGM01) | _BV(WGM00) | _BV(COM0A1);
    OCR0A = 64;
    TCCR0B = _BV(CS00);
    uint8_t a = TCNT0;
    _delay_us(5);
    tcnt_moves = TCNT0 != a;
#else
    TCCR0 = _BV(WGM01) | _BV(WGM00) | _BV(COM01) | _BV(CS00);
    OCR0 = 64;
    uint8_t a = TCNT0;
    _delay_us(5);
    tcnt_moves = TCNT0 != a;
#endif
    for(;;) { }
}
