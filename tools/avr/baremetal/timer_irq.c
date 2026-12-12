/* Timer interrupt: a 1 ms periodic timer interrupt (Timer1 CTC, or TCB0 on the 0-series) counts ticks and toggles
 * the LED; main sleeps in between (SLEEP with sleep enabled, idle mode) and counts its wake-ups.
 * run: 0.0535
 * expect: ticks = 53 +- 1
 * expect-hwuart: wakeups = 48 +- 2     (no wake-up without an interrupt; ticks during the prints wake nobody)
 * expect-softuart: wakeups = 43 +- 2   (a bit-banged line takes 2 ms: two ticks per print)
 * expect-uart: ^tick 10\ntick 20\ntick 30\ntick 40\ntick 50\n$
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"
#include <avr/sleep.h>

volatile uint16_t ticks;
volatile uint16_t wakeups;

ISR(TIMER_VECTOR)
{
    TIMER_ACK();
    ticks++;
    LED_TOGGLE();
}

int main(void)
{
    uint16_t last = 0;
    clock_init();
    uart_init();
    LED_INIT();
    timer_1ms_init();
    set_sleep_mode(SLEEP_MODE_IDLE);
    sei();
    for(;;) {
        sleep_mode();
        wakeups++;
        uint16_t t;
        cli();
        t = ticks;
        sei();
        if(t / 10 != last / 10) {
            uart_puts("tick ");
            uart_putu(t / 10 * 10);
            uart_puts("\n");
        }
        last = t;
    }
}
