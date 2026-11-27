// Ticker, Timeout and wait_us on the KL05Z us_ticker (PIT ch0/ch1 chained count, LPTMR0 events).
#include "mbed.h"

static volatile int ticks;
static volatile int timeouts;

static void on_tick() { ticks++; }
static void on_timeout() { timeouts++; }

int main()
{
    Ticker ticker;
    Timeout timeout;
    Timer t;
    t.start();
    ticker.attach_us(&on_tick, 10000);
    timeout.attach_us(&on_timeout, 50000);
    while(t.read_ms() < 500) {
    }
    ticker.detach();
    int n = ticks;
    printf("ticks %d timeouts %d\r\n", n, timeouts);
    printf("%s ticker\r\n", (n >= 48 && n <= 51) ? "PASS" : "FAIL");
    printf("%s timeout\r\n", timeouts == 1 ? "PASS" : "FAIL");
    int start = t.read_us();
    wait_us(2000);
    int waited = t.read_us() - start;
    printf("wait_us(2000) took %d us\r\n", waited);
    printf("%s wait_us\r\n", (waited >= 2000 && waited < 2200) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
