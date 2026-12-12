/*
 * Tiny hardware layer for the bare-metal ATmega tests: one UART, a 1 ms timer interrupt, the ADC, an LED pin and
 * EEPROM, for the three megaAVR register families:
 *   - classic megaAVR (ATmega48/88/168/328P, 164P/324P/644P/1284P, 640/1280/2560, 32U4): UCSRnA, TIMSK1, ...
 *   - the older megaAVR register map (ATmega8/16/32): UCSRA, TIMSK, MCUCR ...
 *   - megaAVR 0-series (ATmega808 ... ATmega4809): USART0, TCB0, ADC0 ...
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

#if defined(USART0) && defined(TCB0)            /* ---- megaAVR 0-series, tinyAVR 0/1/2-series ---- */
#define FAMILY_XT 1
#if defined(PORTD)                              /* megaAVR 0-series: LED PD6, external interrupt PD2 */
#define LED_PORT         PORTD
#define LED_PIN_bm       PIN6_bm
#define EXT_PORT         PORTD
#define EXT_PIN_bm       PIN2_bm
#define EXT_PINCTRL      PIN2CTRL
#define EXT_VECT         PORTD_PORT_vect
#define TXD_PORT         PORTA
#define TXD_PIN_bm       PIN0_bm
#else                                           /* tinyAVR: pins every package has: LED PA3, interrupt PA2 */
#define FAMILY_TINY_XT 1
#define LED_PORT         PORTA
#define LED_PIN_bm       PIN3_bm
#define EXT_PORT         PORTA
#define EXT_PIN_bm       PIN2_bm
#define EXT_PINCTRL      PIN2CTRL
#define EXT_VECT         PORTA_PORT_vect
#if defined(PORTB)                              /* TXD: PB2 (14 pins and more), PA6 (8 pins) */
#define TXD_PORT         PORTB
#define TXD_PIN_bm       PIN2_bm
#else
#define TXD_PORT         PORTA
#define TXD_PIN_bm       PIN6_bm
#endif
#endif
#define LED_TOGGLE()     (LED_PORT.OUTTGL = LED_PIN_bm)
#define LED_INIT()       (LED_PORT.DIRSET = LED_PIN_bm)
#define TIMER_VECTOR     TCB0_INT_vect
#define TIMER_ACK()      (TCB0.INTFLAGS = TCB_CAPT_bm)

static inline void clock_init(void)
{
    _PROTECTED_WRITE(CLKCTRL.MCLKCTRLB, 0);    /* no prescaler: CLK_PER = 16/20 MHz */
}

static inline void uart_init(void)
{
    TXD_PORT.DIRSET = TXD_PIN_bm;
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
#if !defined(ADC_MODE_gm)                      /* not tinyAVR 2-series */
    TCB0.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
#else
    TCB0.CTRLA = TCB_CLKSEL_DIV1_gc | TCB_ENABLE_bm;    /* tinyAVR 2-series name */
#endif
}

#if defined(ADC_MODE_gm)                       /* tinyAVR 2-series: 12-bit ADC, scaled to 10 bits */
static inline uint16_t adc_read(uint8_t channel)
{
    ADC0.CTRLA = ADC_ENABLE_bm;
    ADC0.CTRLB = ADC_PRESC_DIV16_gc;
    ADC0.CTRLC = ADC_REFSEL_VDD_gc;
    ADC0.CTRLE = 8;
    ADC0.MUXPOS = channel;
    ADC0.COMMAND = ADC_MODE_SINGLE_12BIT_gc | ADC_START_IMMEDIATE_gc;
    while(!(ADC0.INTFLAGS & ADC_RESRDY_bm)) { }
    return (uint16_t)(ADC0.RESULT >> 2);
}
#else
static inline uint16_t adc_read(uint8_t channel)
{
    ADC0.CTRLC = ADC_REFSEL_VDDREF_gc | ADC_PRESC_DIV16_gc;
    ADC0.CTRLA = ADC_ENABLE_bm;
    ADC0.MUXPOS = channel;
    ADC0.COMMAND = ADC_STCONV_bm;
    while(!(ADC0.INTFLAGS & ADC_RESRDY_bm)) { }
    return ADC0.RES;
}
#endif

#else                                           /* ---- classic and older megaAVR, classic and reduced-core tinyAVR ---- */
#if defined(__AVR_TINY__) || defined(TINY_CLASSIC)
#define FAMILY_TINY 1                           /* -DTINY_CLASSIC -DEXTINT_PORT=B -DEXTINT_BIT=2 from run_tests.py */
#endif
#if defined(FAMILY_TINY) && !defined(UCSR0A) && !defined(UCSRA)
#define SOFT_UART 1                             /* no USART: 8N1 on PB0 (TX) and PB1 (RX), half duplex */
#elif defined(UCSR0A)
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

#if defined(FAMILY_TINY)
#define LED_BIT          1
#if defined(TCCR1B) && defined(WGM12) && defined(CS12) && !defined(TC1H)
#define TIMER_16BIT      1                      /* a 16-bit Timer1 with the usual modes */
#if defined(TIM1_COMPA_vect)
#define TIMER_VECTOR     TIM1_COMPA_vect
#else
#define TIMER_VECTOR     TIMER1_COMPA_vect
#endif
#elif defined(TIM0_COMPA_vect)
#define TIMER_VECTOR     TIM0_COMPA_vect
#else
#define TIMER_VECTOR     TIMER0_COMPA_vect
#endif
#else
#define LED_BIT          5
#define TIMER_16BIT      1
#define TIMER_VECTOR     TIMER1_COMPA_vect
#endif
#define LED_TOGGLE()     (PORTB ^= _BV(LED_BIT))
#define LED_INIT()       (DDRB |= _BV(LED_BIT))
#define TIMER_ACK()      do { } while(0)

static inline void clock_init(void)
{
#if defined(FAMILY_TINY)                        /* prescaler off: 8 MHz */
#if defined(CLKPSR)
    CCP = 0xD8;
    CLKPSR = 0;
#elif defined(CLKPCE)
    CLKPR = _BV(CLKPCE);
    CLKPR = 0;
#elif defined(CCP)
    CCP = 0xD8;
    CLKPR = 0;
#endif
#endif
}

#if defined(SOFT_UART)
#define SOFT_BIT (F_CPU / TEST_BAUD)

static inline void uart_init(void)
{
    PORTB |= _BV(0);
    DDRB |= _BV(0);
}

static void __attribute__((noinline)) uart_putc(char c)
{
    uint8_t sreg = SREG;
    uint16_t frame = ((uint16_t)(uint8_t)c << 1) | 0x200;   /* start bit 0, data, stop bit 1 */
    cli();
    for(uint8_t i = 0; i < 10; i++) {
        if(frame & 1) {
            PORTB |= _BV(0);
        } else {
            PORTB &= ~_BV(0);
        }
        frame >>= 1;
        __builtin_avr_delay_cycles(SOFT_BIT - 10);
    }
    SREG = sreg;
}

static inline int uart_ready(void) { return !(PINB & _BV(1)); }

static char __attribute__((noinline)) uart_getc(void)
{
    uint8_t v = 0;
    while(!uart_ready()) { }
    __builtin_avr_delay_cycles(SOFT_BIT + SOFT_BIT / 2 - 10);
    for(uint8_t i = 0; i < 8; i++) {
        v >>= 1;
        if(PINB & _BV(1)) {
            v |= 0x80;
        }
        __builtin_avr_delay_cycles(SOFT_BIT - 9);
    }
    return v;                                   /* in the middle of the stop bit */
}
#else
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
#endif

static inline void timer_1ms_init(void)
{
#if !defined(TIMER_16BIT)                       /* Timer0 in CTC mode, clk/64 */
    OCR0A = F_CPU / 64 / 1000 - 1;
#if defined(TCCR0C)                             /* ATtiny4/5/9/10/102/104: a 16-bit Timer0 */
    TCCR0A = 0;
    TCCR0B = _BV(WGM02) | _BV(CS01) | _BV(CS00);
#elif defined(TCW0)                             /* ATtinyx61: bit 0 of TCCR0A is CTC0 */
    TCCR0A = _BV(0);
    TCCR0B = _BV(CS01) | _BV(CS00);
#else
    TCCR0A = _BV(WGM01);
    TCCR0B = _BV(CS01) | _BV(CS00);
#endif
#if defined(TIMSK0)
    TIMSK0 = _BV(OCIE0A);
#else
    TIMSK |= _BV(OCIE0A);
#endif
#else
    OCR1A = F_CPU / 64 / 1000 - 1;
    TCCR1A = 0;
    TCCR1B = _BV(WGM12) | _BV(CS11) | _BV(CS10);   /* CTC, clk/64 */
#if defined(TIMSK1)
    TIMSK1 = _BV(OCIE1A);
#else
    TIMSK |= _BV(OCIE1A);
#endif
#endif
}

#if defined(FAMILY_TINY) && !defined(ADCSRA)
/* no ADC */
#elif defined(FAMILY_TINY)
static inline uint16_t adc_read(uint8_t channel)
{
#if defined(ADMUXA)                             /* ATtiny441/841/828 */
    ADMUXA = channel;
    ADMUXB = 0;                                 /* Vcc reference */
#elif defined(__AVR_ATtiny48__) || defined(__AVR_ATtiny88__)
    ADMUX = _BV(REFS0) | channel;               /* AVcc reference */
#else
    ADMUX = channel;                            /* REFS = 0: Vcc reference */
#endif
    ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADPS2) | _BV(ADPS1);
    while(ADCSRA & _BV(ADSC)) { }
#if defined(ADCH) || defined(ADCW)
    uint8_t low = ADCL;
    return low | ((uint16_t)ADCH << 8);
#else                                           /* ATtiny5/10: 8 bits, scaled to 10 */
    uint8_t v = ADCL;
    return ((uint16_t)v << 2) | (v >> 6);
#endif
}
#else
static inline uint16_t adc_read(uint8_t channel)
{
    ADMUX = _BV(REFS0) | (channel & 0x07);         /* AVcc reference */
    ADCSRA = _BV(ADEN) | _BV(ADSC) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
    while(ADCSRA & _BV(ADSC)) { }
    return ADC;
}
#endif
#endif

static inline void uart_puts(const char *s)
{
    while(*s) {
        uart_putc(*s++);
    }
}

#if defined(__AVR_TINY__)                       /* 32 bytes of SRAM on the smallest parts */
static void uart_putu(uint16_t v)
{
    char b[5];
#else
static inline void uart_putu(uint32_t v)
{
    char b[11];
#endif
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
