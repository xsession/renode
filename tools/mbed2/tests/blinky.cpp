// GPIO and timing: the red LED toggles every 100 ms (Timer-paced), the console reports each toggle.
#include "mbed.h"

DigitalOut led(LED_RED);

int main()
{
    Timer t;
    t.start();
    printf("blinky start\r\n");
    for(int i = 0; i < 6; i++) {
        led = !led;
        while(t.read_ms() < 100 * (i + 1)) {
        }
        printf("toggle %d at %d ms\r\n", i, t.read_ms());
    }
    printf("blinky done\r\n");
    while(true) {
    }
}
