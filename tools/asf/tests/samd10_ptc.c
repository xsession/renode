/*
 * PTC self-capacitance measurement of Y line 2 with the register sequence of the QTouch-compatible FreeTouch
 * library: set up, then convert with 4x accumulation, poll CONVERT, read RESULT. The test touches the line
 * between the two measurements: untouched and touched hold the results, wco the window comparator flag of a
 * third conversion whose threshold lies between them.
 */
#include <asf.h>

#define PTC_BASE 0x42002C00u
#define R8(o) (*(volatile uint8_t *)(PTC_BASE + (o)))
#define R16(o) (*(volatile uint16_t *)(PTC_BASE + (o)))

volatile uint32_t untouched, touched, wco, measured;

static void delay_loop(volatile uint32_t n)
{
	while (n--) {
	}
}

static uint16_t measure(uint8_t yline)
{
	R8(0x0A) = 0x03;           /* clear EOC and WCO */
	R8(0x10) = 1u << yline;    /* YSELECT */
	R8(0x11) = 0;
	R8(0x1B) = 0;              /* series resistor 0 */
	R8(0x0D) = 2;              /* ADCACCUM: 4 samples */
	R8(0x0C) = 0;              /* no frequency spreading */
	R8(0x18) = 0x00;           /* compensation capacitor 0x2000 */
	R8(0x19) = 0x20;
	R8(0x1A) = 0x3F;           /* integration capacitor */
	R8(0x20) = 0xA4;           /* burst mode */
	R8(0x0D) |= 0x80;          /* CONVERT */
	while (R8(0x0D) & 0x80) {
	}
	return R16(0x1C);
}

int main(void)
{
	system_init();
	/* PA04 (Y line 2 on the D10) to function B, as the library does */
	struct system_pinmux_config pin;
	system_pinmux_get_config_defaults(&pin);
	pin.mux_position = 1;
	system_pinmux_pin_set_config(PIN_PA04, &pin);
	/* PTC clock (GCLK channel 0x14 on the D1x is not documented; the library enables the APBC mask bit) */
	PM->APBCMASK.reg |= 1u << 16;

	R8(0x00) &= ~0x02;         /* disable */
	R8(0x04) &= 0xF0;
	R8(0x0C) &= 0x80;
	R8(0x05) |= 0x01;          /* INIT */
	R8(0x00) |= 0x04;          /* run in standby */
	R8(0x08) = 0x03;           /* interrupts off */
	R8(0x14) |= 1u << 2;       /* YENABLE line 2 */
	R8(0x00) |= 0x02;          /* enable */

	untouched = measure(2);
	measured = 1;
	/* measure until the line reads differently: the test touches it */
	for (uint32_t i = 0; i < 1000000; i++) {
		touched = measure(2);
		if (touched != untouched) {
			break;
		}
		delay_loop(100);
	}
	measured = 2;

	/* window comparator: above threshold A, between the two results */
	R16(0x24) = (uint16_t)((untouched + touched) / 2);
	R8(0x21) = 1;
	measure(2);
	wco = (R8(0x0A) & 0x02) != 0;
	measured = 3;
	while (true) {
	}
}
