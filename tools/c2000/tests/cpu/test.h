/* Self-checking CPU tests: the same functions run on the C28x and on the host; the
 * host results are the expected values. Only fixed-width types (no char: it is 16-bit on
 * the C28x). */
#pragma once
#include <stdint.h>

typedef uint32_t (*test_fn)(void);
extern const test_fn tests[];
extern const char *const test_names[];
extern const int test_count;

#define MAX_TESTS 64

/* debugging: record intermediate values (firmware: trace_buf; host: printed) */
void trace32(uint32_t v);

/* Values that depend on TI's RTS rounding (software division, doubles): the host records
 * them into out/<test>_expect.h; the firmware compares within `ulps` and returns the
 * number of mismatches. */
uint32_t check_f32(float v, uint32_t ulps);
uint32_t check_f64(double v, uint32_t ulps);
