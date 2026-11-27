// SPI0 master (PTA7 MOSI, PTA6 MISO, PTB0 SCK, chip select PTA5 as GPIO) reading the JEDEC ID of a serial
// flash the runner attaches (the MT25Q model: 0x20 0xBB 0x18, 16 MB).
#include "mbed.h"

SPI spi(PTA7, PTA6, PTB0);
DigitalOut cs(PTA5, 1);

int main()
{
    spi.format(8, 0);
    spi.frequency(1000000);
    cs = 0;
    spi.write(0x9F);
    int id0 = spi.write(0);
    int id1 = spi.write(0);
    int id2 = spi.write(0);
    cs = 1;
    printf("JEDEC %02x %02x %02x\r\n", id0, id1, id2);
    printf("%s spi\r\n", (id0 == 0x20 && id1 == 0xBB && id2 == 0x18) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
