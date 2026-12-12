/* ADC: convert channels 0-3 (set to 0.0, 1.25, 2.5 and 5.0 V by the runner with a 5 V reference) and print them.
 * monitor: {adc} SetVoltage 0 0.0
 * monitor: {adc} SetVoltage 1 1.25
 * monitor: {adc} SetVoltage 2 2.5
 * monitor: {adc} SetVoltage 3 5.0
 * run: 0.01
 * expect: result0 = 0 +- 1
 * expect: result1 = 256 +- 2
 * expect: result2 = 512 +- 2
 * expect: result3 = 1023 +- 1
 * expect-uart: ^adc [0-9]+ [0-9]+ [0-9]+ [0-9]+\n
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint16_t result0, result1, result2, result3;

int main(void)
{
    clock_init();
    uart_init();
    result0 = adc_read(0);
    result1 = adc_read(1);
    result2 = adc_read(2);
    result3 = adc_read(3);
    uart_puts("adc ");
    uart_putu(result0);
    uart_putc(' ');
    uart_putu(result1);
    uart_putc(' ');
    uart_putu(result2);
    uart_putc(' ');
    uart_putu(result3);
    uart_puts("\n");
    for(;;) { }
}
