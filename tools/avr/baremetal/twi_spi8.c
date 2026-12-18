/* ATmega8 version of the tree's twi_spi.c: TWI START gives status 0x08, SLA+W to an address nobody answers 0x20 (NACK),
 * STOP; an SPI master transfer (SS = PB2 on the ATmega8) completes with SPIF; Timer2 fast PWM on OC2 (PB3) moves TCNT2;
 * Timer0 (no compare unit on the ATmega8) counts with TCCR0 = clk/1 and sets TOV0 in TIFR (bit 0).
 * parts: atmega8
 * run: 0.005
 * expect: twi_start = 0x08
 * expect: twi_nack = 0x20
 * expect: spi_done = 1
 * expect: tcnt_moves = 1
 * expect: t0_ovf = 1
 * expect: pwm_high = 1
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint8_t twi_start, twi_nack, spi_done, tcnt_moves, t0_ovf, pwm_high;

int main(void)
{
    clock_init();
    TWBR = 72;
    TWCR = _BV(TWINT) | _BV(TWSTA) | _BV(TWEN);
    while(!(TWCR & _BV(TWINT))) { }
    twi_start = TWSR & 0xF8;
    TWDR = 0x50 << 1;
    TWCR = _BV(TWINT) | _BV(TWEN);
    while(!(TWCR & _BV(TWINT))) { }
    twi_nack = TWSR & 0xF8;
    TWCR = _BV(TWINT) | _BV(TWSTO) | _BV(TWEN);

    DDRB |= _BV(PB2) | _BV(PB3) | _BV(PB5);                 /* SS output keeps master mode; OC2; SCK */
    SPCR = _BV(SPE) | _BV(MSTR) | _BV(SPR0);
    SPDR = 0x5A;
    while(!(SPSR & _BV(SPIF))) { }
    spi_done = 1;

    TCCR2 = _BV(WGM21) | _BV(WGM20) | _BV(COM21) | _BV(CS20);   /* fast PWM, non-inverting, clk/1 */
    OCR2 = 200;
    uint8_t a = TCNT2;
    _delay_us(5);
    tcnt_moves = TCNT2 != a;
    uint8_t high = 0;
    for(uint8_t i = 0; i < 100; i++) {
        high |= (PINB & _BV(PB3)) != 0;
    }
    pwm_high = high;

    TIFR = _BV(TOV0);
    TCCR0 = _BV(CS00);
    _delay_us(40);                                          /* 640 cycles: at least two overflows */
    t0_ovf = (TIFR & _BV(TOV0)) != 0;
    for(;;) { }
}
