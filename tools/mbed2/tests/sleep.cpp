// hal_sleep (WFI) and hal_deepsleep (SMC STOPM = VLPS, SLEEPDEEP, WFI) woken by a Timeout (LPTMR0 event);
// PMSTAT reports RUN again afterwards.
#include "mbed.h"
#include "sleep_api.h"

static volatile int fired;
static void on_timeout() { fired++; }

int main()
{
    Timer t;
    t.start();
    Timeout timeout;
    timeout.attach_us(&on_timeout, 30000);
    hal_sleep();
    while(!fired) {
        hal_sleep();
    }
    int slept = t.read_ms();
    printf("sleep woke after %d ms\r\n", slept);
    printf("%s sleep\r\n", (slept >= 29 && slept <= 31) ? "PASS" : "FAIL");
    timeout.attach_us(&on_timeout, 30000);
    int start = t.read_ms();
    while(fired < 2) {
        hal_deepsleep();
    }
    int deep = t.read_ms() - start;
    printf("deepsleep woke after %d ms, PMSTAT 0x%x\r\n", deep, (unsigned)SMC->PMSTAT);
    printf("%s deepsleep\r\n", (deep >= 29 && deep <= 31 && SMC->PMSTAT == 1) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
