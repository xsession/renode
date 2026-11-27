// UART0 receive interrupts (C2.RIE) through RawSerial::attach: the runner types "abc".
#include "mbed.h"

RawSerial pc(USBTX, USBRX, 115200);
static volatile int received;
static char buffer[8];

static void on_rx()
{
    while(pc.readable()) {
        char c = pc.getc();
        if(received < (int)sizeof(buffer) - 1) {
            buffer[received++] = c;
        }
    }
}

int main()
{
    pc.attach(&on_rx, RawSerial::RxIrq);
    pc.printf("listening\r\n");
    Timer t;
    t.start();
    while(received < 3 && t.read_ms() < 800) {
    }
    buffer[received] = 0;
    pc.printf("received %d: %s\r\n", received, buffer);
    pc.printf("%s serial_irq\r\n", (received == 3 && buffer[0] == 'a' && buffer[2] == 'c') ? "PASS" : "FAIL");
    pc.printf("DONE\r\n");
    while(true) {
    }
}
