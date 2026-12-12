/* EEPROM: write a pattern with avr-libc's eeprom_write_block (EEPE/NVM timing), read it back, count matches; the
 * runner also reads the EEPROM content from the model afterwards.
 * run: 0.08
 * expect: matches = 16
 * expect-uart: ^eeprom ok\n
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"

volatile uint8_t matches;

int main(void)
{
    uint8_t out[16], in[16];
    clock_init();
    uart_init();
    for(uint8_t i = 0; i < 16; i++) {
        out[i] = 0xA0 ^ (i * 7);
    }
    eeprom_write_block(out, (void *)16, sizeof out);
    eeprom_read_block(in, (const void *)16, sizeof in);
    for(uint8_t i = 0; i < 16; i++) {
        if(in[i] == out[i]) {
            matches++;
        }
    }
    uart_puts(matches == 16 ? "eeprom ok\n" : "eeprom bad\n");
    for(;;) { }
}
