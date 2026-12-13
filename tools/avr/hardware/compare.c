/*
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 *
 * One program for a real ATmega328P and for Renode: it prints what the chip does, a line per measurement, and the two
 * outputs are compared (compare.py). It drives no pin except TXD, so it can run on any board with a serial port.
 * Lines that start with '~' are only shown side by side: they depend on the chip's own RC oscillator, on analog levels,
 * on the phase a free-running prescaler happens to have, or (interrupt latency) on half steps of Renode's clock: at 16 MHz
 * a cycle is 62.5 ns, its time has whole nanoseconds, so an event in an odd cycle can come one cycle early.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <util/crc16.h>
#include <stdint.h>

static void uart_init(void)
{
    PRR = 0;
    UCSR0A = _BV(U2X0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UBRR0 = 34;                                     /* 57600 at 16 MHz */
    UCSR0B = _BV(TXEN0);
}

static void ch(char c)
{
    while(!(UCSR0A & _BV(UDRE0)));
    UDR0 = c;
}

static void text(const char *p)
{
    for(char c; (c = pgm_read_byte(p)); p++) ch(c);
}

static void hex(uint16_t v, uint8_t digits)
{
    while(digits--)
    {
        uint8_t d = v >> digits * 4 & 15;
        ch(d + (d < 10 ? '0' : 'a' - 10));
    }
}

#define T(s) text(PSTR(s))

static void number(uint16_t v)
{
    char b[6];
    uint8_t n = 0;
    do b[n++] = '0' + v % 10; while(v /= 10);
    ch(' ');
    while(n) ch(b[--n]);
}

static void end(void)
{
    ch('\n');
    while(!(UCSR0A & _BV(UDRE0)));
}

/* ---- every operand of every arithmetic instruction: the results and the flags, as a checksum ---- */

#define EACH(name, code) \
    static uint16_t __attribute__((noinline)) op_##name(uint8_t flags) \
    { \
        uint16_t crc = 0xFFFF; \
        uint8_t a = 0, b = 0; \
        do { do { \
            uint8_t x = a, y = b, f = flags, r0v, r1v; \
            asm volatile("out __SREG__, %2\n\t" code "\n\t" "in %2, __SREG__\n\t" "mov %3, r0\n\t" "mov %4, r1\n\t" "clr __zero_reg__\n\t" \
                         : "+a"(x), "+a"(y), "+r"(f), "=r"(r0v), "=r"(r1v) : : "r0"); \
            (void)r0v; (void)r1v; \
            crc = _crc_xmodem_update(crc, x); \
            crc = _crc_xmodem_update(crc, f); \
            if(MULTIPLIES(#name)) { crc = _crc_xmodem_update(crc, r0v); crc = _crc_xmodem_update(crc, r1v); } \
        } while(++b); } while(++a); \
        return crc; \
    }
#define MULTIPLIES(n) (n[0] == 'm' && n[1] == 'u' || n[0] == 'f')

EACH(add, "add %0, %1")    EACH(adc, "adc %0, %1")    EACH(sub, "sub %0, %1")    EACH(sbc, "sbc %0, %1")
EACH(and, "and %0, %1")    EACH(or, "or %0, %1")      EACH(eor, "eor %0, %1")    EACH(cp, "cp %0, %1")
EACH(cpc, "cpc %0, %1")    EACH(mul, "mul %0, %1")    EACH(muls, "muls %0, %1")  EACH(mulsu, "mulsu %0, %1")
EACH(fmul, "fmul %0, %1")  EACH(fmuls, "fmuls %0, %1") EACH(fmulsu, "fmulsu %0, %1")
EACH(one, "com %0\n\tneg %1\n\tinc %0\n\tasr %1")     EACH(two, "lsr %0\n\tror %1\n\tdec %0\n\tswap %1")
EACH(three, "bst %0, 3\n\tbld %1, 6\n\trol %0\n\tsbci %1, 0x5A\n\tsubi %0, 0x81\n\tandi %1, 0xF3\n\tori %0, 0x18\n\tcpi %1, 0x77")

static void __attribute__((noinline)) words(void)           /* ADIW and SBIW: every value with a few constants */
{
    uint16_t crc = 0xFFFF, v = 0;
    do
    {
        uint16_t p = v, m = v;
        uint8_t f, g;
        asm volatile("adiw %0, 1\n\tin %2, __SREG__\n\tadiw %0, 63\n\tsbiw %1, 1\n\tin %3, __SREG__\n\tsbiw %1, 37" : "+w"(p), "+w"(m), "=r"(f), "=r"(g));
        crc = _crc_xmodem_update(crc, f ^ p);
        crc = _crc_xmodem_update(crc, g ^ p >> 8);
        crc = _crc_xmodem_update(crc, m);
    } while(++v);
    T("words "); hex(crc, 4); end();
}

/* ---- clock cycles of each instruction, by timer 1 at the full clock ---- */

uint8_t cell[8] __attribute__((used));

#define CYCLES(name, before, code, after) \
    do { \
        uint8_t l0, h0, l1, h1; \
        asm volatile("push r28\n\tpush r29\n\t" before "\n\t" \
                     "lds %0, 0x84\n\tlds %1, 0x85\n\t" code "\n\tlds %2, 0x84\n\tlds %3, 0x85\n\t" after "\n\tpop r29\n\tpop r28\n\tclr r1" \
                     : "=&r"(l0), "=&r"(h0), "=&r"(l1), "=&r"(h1) \
                     : : "r0", "r18", "r19", "r20", "r21", "r22", "r23", "r24", "r25", "r26", "r27", "r30", "r31", "memory"); \
        T(name); number((uint16_t)((h1 << 8 | l1) - (h0 << 8 | l0)) - 4); ch(';'); \
    } while(0)

#define XP "ldi r26, lo8(cell)\n\tldi r27, hi8(cell)"
#define YP "ldi r28, lo8(cell)\n\tldi r29, hi8(cell)"
#define ZP "ldi r30, lo8(cell)\n\tldi r31, hi8(cell)"
#define FZ "ldi r30, 0\n\tldi r31, 0"

static void cycles(void)
{
    cli();
    TCCR1A = 0;
    TCCR1B = 1;
    T("cycles ");
    CYCLES("nothing", "", "", "");
    CYCLES("nop", "", "nop", "");
    CYCLES("add", "", "add r18, r19", "");
    CYCLES("adiw", "", "adiw r24, 1", "");
    CYCLES("mul", "", "mul r18, r19", "");
    CYCLES("fmuls", "", "fmuls r18, r19", "");
    CYCLES("movw", "", "movw r18, r20", "");
    CYCLES("ldX", XP, "ld r18, X", "");
    CYCLES("ldX+", XP, "ld r18, X+", "");
    CYCLES("ld-X", XP, "ld r18, -X", "");
    CYCLES("ldY+", YP, "ld r18, Y+", "");
    CYCLES("lddZ", ZP, "ldd r18, Z+3", "");
    CYCLES("ld-Z", ZP, "ld r18, -Z", "");
    CYCLES("stX", XP, "st X, r18", "");
    CYCLES("st-X", XP "\n\tadiw r26, 1", "st -X, r18", "");
    CYCLES("stdY", YP, "std Y+3, r18", "");
    CYCLES("ldIO", "ldi r30, 0x3E\n\tldi r31, 0", "ld r18, Z", "");
    CYCLES("lds", "", "lds r18, cell", "");
    CYCLES("sts", "", "sts cell, r18", "");
    CYCLES("in", "", "in r18, 0x1E", "");
    CYCLES("out", "", "out 0x1E, r18", "");
    CYCLES("sbi", "", "sbi 0x1E, 2", "");
    CYCLES("cbi", "", "cbi 0x1E, 2", "");
    CYCLES("push", "", "push r18", "pop r18");
    CYCLES("pop", "push r18", "pop r18", "");
    CYCLES("lpm", FZ, "lpm r18, Z", "");
    CYCLES("lpm+", FZ, "lpm r18, Z+", "");
    CYCLES("lpm0", FZ, "lpm", "");
    CYCLES("rjmp", "", "rjmp 1f\n1:", "");
    CYCLES("jmp", "", "jmp 1f\n1:", "");
    CYCLES("ijmp", "ldi r30, lo8(gs(1f))\n\tldi r31, hi8(gs(1f))", "ijmp\n1:", "");
    CYCLES("rcall", "", "rcall 1f\n1:", "pop r18\n\tpop r18");
    CYCLES("call", "", "call 1f\n1:", "pop r18\n\tpop r18");
    CYCLES("icall", "ldi r30, lo8(gs(1f))\n\tldi r31, hi8(gs(1f))", "icall\n1:", "pop r18\n\tpop r18");
    CYCLES("rcall+ret", "", "rcall 2f\n\trjmp 1f\n2:\tret\n1:", "");
    CYCLES("rcall+reti", "", "rcall 2f\n\trjmp 1f\n2:\treti\n1:", "cli");
    CYCLES("brTaken", "sec", "brcs 1f\n1:", "");
    CYCLES("brNot", "clc", "brcs 1f\n1:", "");
    CYCLES("cpseSkip1", "", "cpse r18, r18\n\tnop", "");
    CYCLES("cpseSkip2", "", "cpse r18, r18\n\tlds r18, cell", "");
    CYCLES("cpseNot", "ldi r18, 1\n\tldi r19, 2", "cpse r18, r19\n\tnop", "");
    CYCLES("sbrsSkip", "ldi r18, 1", "sbrs r18, 0\n\tnop", "");
    CYCLES("sbrsSkip2", "ldi r18, 1", "sbrs r18, 0\n\tjmp 1f\n1:", "");
    CYCLES("sbrcNot", "ldi r18, 1", "sbrc r18, 0\n\tnop", "");
    CYCLES("sbisSkip", "sbi 0x1E, 0", "sbis 0x1E, 0\n\tnop", "");
    CYCLES("sbicNot", "sbi 0x1E, 0", "sbic 0x1E, 0\n\tnop", "");
    CYCLES("wdr", "", "wdr", "");
    CYCLES("sleepOff", "", "sleep", "");
    CYCLES("swap", "", "swap r18", "");
    CYCLES("bst", "", "bst r18, 2", "");
    end();
}

/* ---- interrupts ---- */

static volatile uint16_t seen;
static volatile uint8_t order[12], taken;

ISR(TIMER1_COMPA_vect, ISR_NAKED)                   /* the first thing it does is read the timer */
{
    asm volatile("push r24\n\tlds r24, 0x84\n\tsts seen, r24\n\tlds r24, 0x85\n\tsts seen+1, r24\n\tpop r24\n\treti");
}

static void __attribute__((noinline)) latency(void)
{
    T("~latency");
    TCCR1A = 0;
    for(uint8_t when = 60; when < 72; when++)
    {
        uint16_t back;
        uint8_t l, h;
        TCCR1B = 0;
        TCNT1 = 0;
        OCR1A = when;
        TIFR1 = 0xFF;
        TIMSK1 = _BV(OCIE1A);
        seen = 0;
        sei();
        TCCR1B = 1;
        asm volatile(".rept 20\n\tnop\n\t.endr\n\t.rept 10\n\tnop\n\tlds r18, cell\n\trjmp 1f\n1:\tcall 2f\n\trjmp 3f\n2:\tret\n3:\n\t.endr\n\t"
                     "lds %0, 0x84\n\tlds %1, 0x85" : "=r"(l), "=r"(h) : : "r18");
        back = h << 8 | l;
        cli();
        TIMSK1 = 0;
        number(seen - when);
        ch('/');
        number(back);
    }
    end();
    T("~wake");                                      /* the same out of the idle sleep */
    for(uint8_t when = 200; when < 206; when++)
    {
        TCCR1B = 0;
        TCNT1 = 0;
        OCR1A = when;
        TIFR1 = 0xFF;
        TIMSK1 = _BV(OCIE1A);
        set_sleep_mode(SLEEP_MODE_IDLE);
        sleep_enable();
        sei();
        TCCR1B = 1;
        sleep_cpu();
        uint16_t back = TCNT1;
        cli();
        sleep_disable();
        TIMSK1 = 0;
        number(seen - when);
        ch('/');
        number(back);
    }
    end();
}

ISR(TIMER1_OVF_vect) { order[taken++] = 'o'; }
ISR(TIMER1_COMPB_vect) { order[taken++] = 'b'; }
ISR(TIMER0_COMPA_vect) { order[taken++] = '0'; }
ISR(TIMER2_OVF_vect) { order[taken++] = '2'; }
ISR(SPI_STC_vect) { order[taken++] = 's'; }
ISR(ANALOG_COMP_vect) { order[taken++] = 'c'; ACSR = _BV(ACD); }
ISR(EE_READY_vect) { order[taken++] = 'e'; EECR = 0; }
ISR(PCINT2_vect) { order[taken++] = 'p'; }

static void priorities(void)
{
    cli();
    taken = 0;
    TCCR0A = TCCR0B = TCCR1A = TCCR1B = TCCR2A = TCCR2B = 0;
    TCNT1 = 0xFFF0; OCR1B = 0xFFF8; TIFR1 = 0xFF; TIMSK1 = _BV(TOIE1) | _BV(OCIE1B);
    TCNT0 = 0; OCR0A = 10; TIFR0 = 0xFF; TIMSK0 = _BV(OCIE0A);
    TCNT2 = 250; TIFR2 = 0xFF; TIMSK2 = _BV(TOIE2);
    PORTB |= _BV(2);
    SPCR = _BV(SPE) | _BV(MSTR) | _BV(SPIE);
    SPDR = 0x55;
    EECR = _BV(EERIE);
    TCCR2B = 1; TCCR0B = 1; TCCR1B = 1;
    __builtin_avr_delay_cycles(400);
    TCCR2B = 0; TCCR0B = 0; TCCR1B = 0;
    sei();
    __builtin_avr_delay_cycles(1000);
    cli();
    SPCR = 0; TIMSK0 = TIMSK1 = TIMSK2 = 0;
    T("priorities ");
    for(uint8_t i = 0; i < taken && i < sizeof order; i++) ch(order[i]);
    end();
}

/* ---- timers: the count and the flags after exact times, in every mode ---- */

#define AFTER(n, count, flags) do { __builtin_avr_delay_cycles(n); uint16_t c = count; uint8_t f = flags; ch(' '); hex(c, sizeof(count) * 2); ch(':'); hex(f, 2); } while(0)

static void timers(void)
{
    static const uint8_t modes0[] PROGMEM = {0, 1, 2, 3, 5, 7};
    cli();
    for(uint8_t m = 0; m < sizeof modes0; m++)
    {
        uint8_t mode = pgm_read_byte(&modes0[m]);
        for(uint8_t cs = 1; cs < 4; cs++)
        {
            for(uint8_t which = 0; which < 2; which++)
            {
                volatile uint8_t *const a = which ? &TCCR2A : &TCCR0A, *const b = which ? &TCCR2B : &TCCR0B, *const n = which ? &TCNT2 : &TCNT0;
                volatile uint8_t *const tifr = which ? &TIFR2 : &TIFR0;
                T("timer"); ch(which ? '2' : '0'); T(" mode "); ch('0' + mode); T(" clock "); ch('0' + cs);
                for(uint8_t wait = 0; wait < 5; wait++)
                {
                    *b = 0;
                    *a = mode & 3;
                    if(which) { OCR2A = 100; OCR2B = 40; } else { OCR0A = 100; OCR0B = 40; }
                    *b = (mode & 4) << 1;
                    *n = 0;
                    *tifr = 0xFF;
                    GTCCR = _BV(PSRASY) | _BV(PSRSYNC);
                    *b = (mode & 4) << 1 | cs;
                    switch(wait)
                    {
                    case 0: __builtin_avr_delay_cycles(37); break;
                    case 1: __builtin_avr_delay_cycles(341); break;
                    case 2: __builtin_avr_delay_cycles(790); break;
                    case 3: __builtin_avr_delay_cycles(3001); break;
                    default: __builtin_avr_delay_cycles(20011); break;
                    }
                    uint8_t c = *n, f = *tifr;
                    *b = 0;
                    ch(' '); hex(c, 2); ch(':'); hex(f, 2);
                }
                end();
            }
        }
    }
    for(uint8_t mode = 0; mode < 16; mode++)
    {
        if(mode == 13) continue;                    /* reserved */
        T("timer1 mode "); number(mode);
        for(uint8_t wait = 0; wait < 5; wait++)
        {
            TCCR1B = 0;
            TCCR1A = mode & 3;
            TCCR1B = (mode & 12) << 1;
            ICR1 = 700;
            OCR1A = 900;
            OCR1B = 300;
            TCNT1 = 0;
            TIFR1 = 0xFF;
            TCCR1B = (mode & 12) << 1 | 1;
            switch(wait)
            {
            case 0: __builtin_avr_delay_cycles(37); break;
            case 1: __builtin_avr_delay_cycles(341); break;
            case 2: __builtin_avr_delay_cycles(950); break;
            case 3: __builtin_avr_delay_cycles(3001); break;
            default: __builtin_avr_delay_cycles(60011); break;
            }
            uint16_t c = TCNT1;
            uint8_t f = TIFR1;
            ch(' '); hex(c, 4); ch(':'); hex(f, 2);
        }
        end();
    }
    TCCR1A = TCCR1B = 0;
}

/* the clock at which the first counts come after the prescaler is reset and the timer started */
#define PHASE(gap) \
    uint8_t started##gap(uint8_t nops, uint8_t cs, uint8_t reset); \
    asm(".section .text.started" #gap ",\"ax\",@progbits\n.global started" #gap "\nstarted" #gap ":\n\t" \
        "ldi r30, lo8(gs(1f))\n\tldi r31, hi8(gs(1f))\n\tsub r30, r24\n\tsbc r31, r1\n\t" \
        "out 0x23, r20\n\t.rept " #gap "\n\tnop\n\t.endr\n\tout 0x25, r22\n\tijmp\n\t.rept 48\n\tnop\n\t.endr\n1:\tin r24, 0x26\n\tret\n.text"); \
    static void phase##gap(uint8_t cs, uint8_t reset, uint8_t other) \
    { \
        if(!reset) ch('~'); \
        T("prescaler " #gap); ch(' '); ch('0' + cs); ch('0' + reset); ch('0' + other); ch(' '); \
        TCCR1A = 0; \
        TCCR1B = other; \
        for(uint8_t n = 0; n < 48; n++) \
        { \
            TCCR0B = 0; \
            TCCR0A = 0; \
            TCNT0 = 0; \
            hex(started##gap(n, cs, reset), 1); \
        } \
        TCCR0B = TCCR1B = 0; \
        end(); \
    }
PHASE(0) PHASE(3) PHASE(7)

/* ---- which bits of the registers exist ---- */

static void registers(void)
{
    static const uint8_t list[] PROGMEM = {
        0x25, 0x28, 0x2B, 0x35, 0x36, 0x37, 0x3B, 0x3C, 0x3D, 0x3E, 0x41, 0x42, 0x43, 0x44, 0x45, 0x47, 0x48, 0x4A, 0x4B, 0x50, 0x53,
        0x55, 0x64, 0x68, 0x69, 0x6B, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x7B, 0x7C, 0x7E, 0x7F, 0x80, 0x81, 0x82, 0x86, 0x87, 0x88,
        0x8A, 0xB0, 0xB1, 0xB3, 0xB4, 0xB8, 0xBA, 0xBD };
    cli();
    for(uint8_t i = 0; i < sizeof list; i++)
    {
        uint8_t a = pgm_read_byte(&list[i]);
        volatile uint8_t *r = (volatile uint8_t *)(uint16_t)a;
        uint8_t was = *r, ones, zeros;
        while(!(UCSR0A & _BV(UDRE0)));
        __builtin_avr_delay_cycles(6000);           /* the serial port is at rest: some registers stop it */
        *r = 0xFF;
        asm volatile("nop\n\tnop");
        ones = *r;
        *r = 0;
        asm volatile("nop\n\tnop");
        zeros = *r;
        *r = was;
        if(a == 0x64) uart_init();
        T("register "); hex(a, 2); ch(' '); hex(ones, 2); ch(' '); hex(zeros, 2); end();
    }
    PORTB = PORTC = PORTD = 0;
}

/* ---- serial port, SPI, ADC, EEPROM: how long they take ---- */

#define SPEND(name, start, done) \
    do { \
        TCCR1A = 0; TCCR1B = 1; TIFR1 = 0xFF; TCNT1 = 0; \
        start; \
        while(!(done) && !(TIFR1 & _BV(TOV1))); \
        uint16_t t = TCNT1; \
        T(name); number(TIFR1 & _BV(TOV1) ? 0 : t); \
    } while(0)

static void peripherals(void)
{
    cli();
    ch('\n');
    while(!(UCSR0A & _BV(UDRE0)));
    __builtin_avr_delay_cycles(10000);
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    TCCR1A = 0; TCCR1B = 1; TIFR1 = 0xFF; TCNT1 = 0;
    UDR0 = ' ';
    while(!(UCSR0A & _BV(TXC0)));
    uint16_t sent = TCNT1;
    T("usart"); number((sent + 140) / 280); end();              /* in bit times */
    PORTB |= _BV(2);                                            /* SS high, or the SPI stops being master */
    for(uint8_t d = 0; d < 8; d++)
    {
        SPCR = _BV(SPE) | _BV(MSTR) | (d & 3);
        SPSR = d >> 2;
        SPEND("spi", SPDR = 0xA5, SPSR & _BV(SPIF));
        (void)SPDR;
        T(" again"); SPDR = 1; SPDR = 2; hex(SPSR & 0x40, 2);   /* write collision */
        while(!(SPSR & _BV(SPIF)));
        (void)SPDR;
        hex(SPSR, 2);
        end();
    }
    SPCR = 0;
    PORTB = 0;
    ADMUX = _BV(REFS0) | 15;                                    /* 0 V against the supply */
    for(uint8_t p = 2; p < 8; p++)
    {
        ADCSRA = 0;
        ADCSRA = _BV(ADEN) | p;
        uint16_t once;
        TCCR1A = 0; TCCR1B = 1; TCNT1 = 0;
        ADCSRA |= _BV(ADSC); while(ADCSRA & _BV(ADSC));
        once = TCNT1;
        ADCSRA |= _BV(ADSC); while(ADCSRA & _BV(ADSC));
        uint16_t twice = TCNT1;
        T("adc"); number(once); number(twice);
        number(ADC);
        hex(ADCSRA, 2);
        end();
    }
    ADMUX = _BV(REFS0) | 14;                                    /* the 1.1 V reference against the supply */
    __builtin_avr_delay_cycles(160000);
    ADCSRA |= _BV(ADSC); while(ADCSRA & _BV(ADSC));
    ADCSRA |= _BV(ADSC); while(ADCSRA & _BV(ADSC));
    T("~bandgap"); number(ADC); end();
    ADCSRA = 0;
    uint8_t *const e = (uint8_t *)1000;
    static const uint8_t how[] PROGMEM = {0, _BV(EEPM0), _BV(EEPM1)};
    for(uint8_t m = 0; m < 3; m++)                              /* write, erase only, write only */
    {
        uint8_t mode = pgm_read_byte(&how[m]);
        EEAR = (uint16_t)e;
        EEDR = 0x3C;
        EECR = mode;
        TCCR1A = 0; TCCR1B = 3; TCNT1 = 0;
        EECR = mode | _BV(EEMPE);
        EECR |= _BV(EEPE);
        while(EECR & _BV(EEPE));
        uint16_t t = TCNT1;
        T("~eeprom us"); number(t * 4); end();
        T("eeprom "); hex(eeprom_read_byte(e), 2); end();
    }
    EEAR = (uint16_t)e;
    EECR = _BV(EEPE);                                           /* without its enable bit nothing happens */
    T("eeprom locked "); hex(EECR, 2); end();
}

static volatile uint8_t bites;
ISR(WDT_vect) { bites++; }

static void watchdog(void)
{
    cli();
    TCCR1A = 0; TCCR1B = 3; TCNT1 = 0;
    bites = 0;
    wdt_reset();
    WDTCSR = _BV(WDCE) | _BV(WDE);
    WDTCSR = _BV(WDIE) | _BV(WDP0);                             /* 32 ms, interrupt only */
    sei();
    while(!bites);
    uint16_t t = TCNT1;
    cli();
    MCUSR = 0;
    WDTCSR = _BV(WDCE) | _BV(WDE);
    WDTCSR = 0;
    T("~watchdog us"); number(t * 4); end();
    WDTCSR = _BV(WDIE);                                         /* no timed sequence: WDIE alone may change */
    T("watchdog "); hex(WDTCSR, 2); end();
    WDTCSR = 0;
}

int main(void)
{
    cli();
    MCUSR = 0;
    wdt_disable();
    DDRB = DDRC = DDRD = PORTB = PORTC = PORTD = 0;
    TIMSK0 = TIMSK1 = TIMSK2 = 0;
    uart_init();
    T("\nBEGIN\n");
    cycles();
    latency();
    priorities();
    timers();
    phase0(1, 3, 0);
    phase0(2, 3, 0); phase3(2, 3, 0);               /* only this timer uses the prescaler */
    phase0(2, 0, 0); phase3(2, 0, 0);               /* and without the reset */
    phase0(2, 3, 1); phase3(2, 3, 1);               /* timer 1 runs, at the full clock */
    phase0(2, 3, 2); phase3(2, 3, 2);               /* timer 1 uses the prescaler too */
    phase0(2, 0, 2); phase3(2, 0, 2);
    registers();
    __builtin_avr_delay_cycles(6000);
    uart_init();
    peripherals();
    watchdog();
    words();
#define ONE(n) T("op " #n " "); hex(op_##n(0x00), 4); ch(' '); hex(op_##n(0xFF & ~_BV(SREG_I)), 4); end()
    ONE(add); ONE(adc); ONE(sub); ONE(sbc); ONE(and); ONE(or); ONE(eor); ONE(cp); ONE(cpc);
    ONE(mul); ONE(muls); ONE(mulsu); ONE(fmul); ONE(fmuls); ONE(fmulsu); ONE(one); ONE(two); ONE(three);
    T("END\n");
    for(;;);
}
