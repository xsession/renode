// I2C0 master with the FRDM-KL05Z MMA8451Q (0x1D): WHO_AM_I, CTRL_REG1 write, a 6-byte burst read of
// OUT_X/Y/Z after a repeated start, a missing-device NACK. The runner sets X = 0.5 g, Y = -0.25 g, Z = 1 g.
#include "mbed.h"

I2C i2c(PTB4, PTB3);
static const int addr = 0x1D << 1;

static int read_regs(char reg, char *data, int len)
{
    if(i2c.write(addr, &reg, 1, true) != 0) {
        return -1;
    }
    return i2c.read(addr, data, len);
}

static int axis(const char *d)
{
    int v = (int16_t)((d[0] << 8) | d[1]) >> 2;   // 14-bit, left-justified
    return v * 1000 / 4096;                         // mg at +/-2 g
}

int main()
{
    char who = 0;
    read_regs(0x0D, &who, 1);
    printf("WHO_AM_I 0x%x\r\n", who);
    printf("%s whoami\r\n", who == 0x1A ? "PASS" : "FAIL");
    char ctrl[2] = {0x2A, 0x01};
    i2c.write(addr, ctrl, 2);
    char d[6];
    read_regs(0x01, d, 6);
    int x = axis(d), y = axis(d + 2), z = axis(d + 4);
    printf("x %d y %d z %d mg\r\n", x, y, z);
    printf("%s accel\r\n", (x == 500 && y == -250 && z == 1000) ? "PASS" : "FAIL");
    char dummy = 0;
    int nack = i2c.read(0x50 << 1, &dummy, 1);
    printf("%s nack\r\n", nack != 0 ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
