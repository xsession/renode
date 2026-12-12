/* Watchdog: the first boot (power-on) enables the watchdog (15 ms) and waits for it; the second boot sees the
 * watchdog reset flag, keeps the watchdog fed for a while, then stops it.
 * run: 0.06
 * expect-uart: ^boot por\nboot wdt\nfed\n$
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include "avr_test.h"
#include <avr/wdt.h>

#if defined(FAMILY_XT)
/* avr-libc 2.0 (the Arduino/Atmel 7.3 toolchain) maps WDTO_15MS to 0 on the 0-series, which turns the watchdog off:
 * set the 16-cycle (16 ms) period directly. */
#define WDT_ON_15MS() _PROTECTED_WRITE(WDT.CTRLA, WDT_PERIOD_16CLK_gc)
#else
#define WDT_ON_15MS() wdt_enable(WDTO_15MS)
#endif

static uint8_t reset_flags(void)
{
#if defined(FAMILY_XT)
    uint8_t f = RSTCTRL.RSTFR;
    RSTCTRL.RSTFR = f;
    return (f & RSTCTRL_WDRF_bm) ? 1 : 0;
#elif defined(RSTFLR)
    uint8_t f = RSTFLR;
    RSTFLR = 0;
    return (f & _BV(WDRF)) ? 1 : 0;
#elif defined(MCUCSR)
    uint8_t f = MCUCSR;
    MCUCSR = 0;
    return (f & _BV(WDRF)) ? 1 : 0;
#else
    uint8_t f = MCUSR;
    MCUSR = 0;
    return (f & _BV(WDRF)) ? 1 : 0;
#endif
}

int main(void)
{
    uint8_t wdt = reset_flags();
    wdt_disable();
    clock_init();
    uart_init();
    if(!wdt) {
        uart_puts("boot por\n");
        WDT_ON_15MS();
        for(;;) { }
    }
    uart_puts("boot wdt\n");
    WDT_ON_15MS();
    for(uint8_t i = 0; i < 30; i++) {
        _delay_ms(1);
        wdt_reset();
    }
    wdt_disable();
    uart_puts("fed\n");
    for(;;) { }
}
