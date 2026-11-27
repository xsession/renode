// PORTA pin interrupts through InterruptIn on PTA11 (the runner drives the pin: up, down, up), with the core
// sleeping (sleep(): WFI) between edges.
#include "mbed.h"

static volatile int rises, falls;
static void on_rise() { rises++; }
static void on_fall() { falls++; }

int main()
{
    InterruptIn pin(PTA11);
    pin.rise(&on_rise);
    pin.fall(&on_fall);
    printf("waiting for edges\r\n");
    Timer t;
    t.start();
    while(rises + falls < 3 && t.read_ms() < 1500) {
        sleep();
    }
    printf("rises %d falls %d\r\n", rises, falls);
    printf("%s interrupt\r\n", (rises == 2 && falls == 1) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
