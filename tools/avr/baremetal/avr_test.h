/*
 * Tiny hardware layer for the bare-metal ATmega tests: one UART, a 1 ms timer interrupt, the ADC, an LED pin and
 * EEPROM, for the three megaAVR register families:
 *   - classic megaAVR (ATmega48/88/168/328P, 164P/324P/644P/1284P, 640/1280/2560, 32U4): UCSRnA, TIMSK1, ...
 *   - the older megaAVR register map (ATmega8/16/32): UCSRA, TIMSK, MCUCR ...
 *   - megaAVR 0-series (ATmega808 ... ATmega4809): USART0, TCB0, ADC0 ...
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#ifndef AVR_TEST_H
#define AVR_TEST_H

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/eeprom.h>
#include <util/delay.h>
#include <stdint.h>

#define TEST_BAUD 38400UL

#if defined(USART0) && defined(TCB0)            /* ---- megaAVR 0-series ---- */
#define FAMILY_XT 1
#define LED_TOGGLE()     (PORTD.OUTTGL = PIN6_bm)
#define LED_INIT()       (PORTD.DIRSET = PIN6_bm)
#define TIMER_VECTOR     TCB0_INT_vect
#define TIMER_ACK()      (TCB0.INTFLAGS = TCB_CAPT_bm)

static inline void clock_init(void)
{
    _PROTECTED_WRITE(CLKCTRL.MCLKCTRLB, 0);    /* no prescaler: CLK_PER = 16 MHz */
}

static inline void uart_init(void)
{
    PORTA.DIRSET = PIN0_bm;                     /* TXD0 on PA0 */
    USART0.BAUD = (uint16_t)((64UL * F_CPU) / (16UL * TEST_BAUD));
    USART0.CTRLB = USART_TXEN_bm | USART_RXEN_bm;
}

static inline void uart_putc(char c)
{
    while(!(USART0.STATUS & USART_DREIF_bm)) { }
    USART0.TXDATAL = c;
}

static inline int uart_ready(void) { return (USART0.STATUS & USART_RXCIF_bm) != 0; }
static inline char uart_getc(void) { while(!uart_ready()) { } return USART0.RXDATAL; }

static inline void timer_1ms_init(void)
{
    TCB0.CCMP = F_CPU / 1000 - 1;
    TCB0.INTCTRL = TCB_CAPT_bm;
    TCB0.CTRLB = TCB_CNTMODE_INT_gc;
    TCB0.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
}

static inline uint16_t adc_read(uint8_t channel)
{
    ADC0.CTRLC = ADC_REFSEL_VDDREF_gc | ADC_PRESC_DIV16_gc;
    ADC0.CTRLA = ADC_ENABLE_bm;
    ADC0.MUXPOS = channel;
    ADC0.COMMAND = ADC_STCONV_bm;
    while(!(ADC0.INTFLAGS & ADC_RESRDY_bm)) { }
    return ADC0.RES;
}

#else                                           /* ---- classic and older megaAVR ---- */
#if defined(UCSR0A)
#define UA UCSR0A
#define UB UCSR0B
#define UBL UBRR0L
#define UBH UBRR0H
#define UD UDR0
#define U_UDRE UDRE0
#define U_RXC RXC0
#define U_RXEN RXEN0
#define U_TXEN TXEN0
#elif defined(UCSR1A)                           /* ATmega32U4: USART1 */
#define UA UCSR1A
#define UB UCSR1B
#define UBL UBRR1L
#define UBH UBRR1H
#define UD UDR1
#define U_UDRE UDRE1
#define U_RXC RXC1
#define U_RXEN RXEN1
#define U_TXEN TXEN1
#else                                           /* ATmega8/16/32 */
#define FAMILY_OLD 1
#define UA UCSRA
#define UB UCSRB
#define UBL UBRRL
#define UBH UBRRH
#define UD UDR
#define U_UDRE UDRE
#define U_RXC RXC
#define U_RXEN RXEN
#define U_TXEN TXEN
#endif

#define LED_TOGGLE()     (PORTB ^= _BV(PB5))
#define LED_INIT()       (DDRB |= _BV(PB5))
#define TIMER_VECTOR     TIMER1_COMPA_vect
#define TIMER_ACK()      do { } while(0)

static inline void clock_init(void) { }

static inline void uart_init(void)
{
    uint16_t ubrr = (uint16_t)(F_CPU / (16UL * TEST_BAUD) - 1);
    UBH = ubrr >> 8;
    UBL = ubrr & 0xFF;
    UB = _BV(U_RXEN) | _BV(U_TXEN);
}

static inline void uart_putc(char c)
{
    while(!(UA & _BV(U_UDRE))) { }
    UD = c;
}

static inline int uart_ready(void) { return (UA & _BV(U_RXC)) != 0; }
static inline char uart_getc(void) { while(!uart_ready()) { } return UD; }

static inline void timer_1ms_init(void)
{
    OCR1A = F_CPU / 64 / 1000 - 1;
    TCCR1A = 0;
    TCCR1B = _BV(WGM12) | _BV(CS11) | _BV(CS10);   /* CTC, clk/64 */
#if defined(TIMSK1)
    TIMSK1 = _BV(OCIE1A);
#else
    TIMSK |= _BV(OCIE1A);
#endif
}

static inline uint16_t adc_read(uint8_t channel)
{
    ADMUX = _BV(REFS0) | (channel & 0x07);         /* AVcc reference */
    ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
    while(ADCSRA & _BV(ADSC)) { }
    return ADC;
}
#endif

static inline void uart_puts(const char *s)
{
    while(*s) {
        uart_putc(*s++);
    }
}

static inline void uart_putu(uint32_t v)
{
    char b[11];
    int i = 0;
    do {
        b[i++] = '0' + v % 10;
        v /= 10;
    } while(v);
    while(i) {
        uart_putc(b[--i]);
    }
}

#endif
