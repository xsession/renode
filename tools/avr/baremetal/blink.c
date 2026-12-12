/* Blink: toggle the LED every 10 ms with a calibrated busy-wait (_delay_ms); the count after 100 ms checks the
 * instruction timing of the core (every instruction's cycle count).
 * run: 0.1005
 * expect: toggles = 10 +- 1
 * expect-uart: ^blink\n
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint16_t toggles;

int main(void)
{
    clock_init();
    uart_init();
    LED_INIT();
    uart_puts("blink\n");
    for(;;) {
        _delay_ms(10);
        LED_TOGGLE();
        toggles++;
    }
}
