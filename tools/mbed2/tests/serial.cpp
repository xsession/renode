// UART0 reception: echo a typed line in upper case (RDRF polling through serial_getc).
#include "mbed.h"

RawSerial pc(USBTX, USBRX, 115200);

int main()
{
    char line[32];
    int n = 0;
    pc.printf("type a line\r\n");
    while(n < (int)sizeof(line) - 1) {
        int c = pc.getc();
        if(c == '\r' || c == '\n') {
            break;
        }
        line[n++] = (c >= 'a' && c <= 'z') ? c - 32 : c;
    }
    line[n] = 0;
    pc.printf("got %s\r\n", line);
    pc.printf("%s serial\r\n", n == 5 ? "PASS" : "FAIL");
    pc.printf("DONE\r\n");
    while(true) {
    }
}
