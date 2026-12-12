/* UART echo: print a banner, then send back every received byte in upper case.
 * run: 0.01
 * uart-in: hello avr
 * run: 0.02
 * expect-uart: ^ready\nHELLO AVR$
 * expect: received = 9
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint8_t received;

int main(void)
{
    clock_init();
    uart_init();
    uart_puts("ready\n");
    for(;;) {
        char c = uart_getc();
        received++;
        uart_putc(c >= 'a' && c <= 'z' ? c - 32 : c);
    }
}
