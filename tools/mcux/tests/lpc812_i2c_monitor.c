/*
 * I2C monitor (UM10601 15.7.4). First the interface only monitors: an external master addresses 0x50, which
 * nobody here answers (the monitor sees the address with START and NACK, then the bus going idle). Then it is
 * also the slave at 0x7E: the external master writes AA 55 to it, and the monitor sees the address and both data
 * bytes. MONRXDAT values: data | 0x100 START | 0x200 repeated START | 0x400 NACK.
 */
#include "common_lpc8xx.h"

#define CFG_SLVEN (1u << 1)
#define CFG_MONEN (1u << 2)
#define STAT_SLVPENDING (1u << 8)
#define STAT_MONRDY (1u << 16)
#define STAT_MONIDLE (1u << 19)

int main(void)
{
    board_start();
    CLOCK_EnableClock(kCLOCK_I2c0);
    I2C0->SLVADR[0] = 0x7Eu << 1;
    I2C0->CFG = CFG_MONEN;
    PRINTF("I2C monitor start\r\n");
    uint32_t seen[8];
    uint32_t n = 0;
    uint32_t phase = 0;
    for (;;)
    {
        uint32_t stat = I2C0->STAT;
        if (stat & STAT_MONRDY)
        {
            uint32_t value = I2C0->MONRXDAT & 0x7FFu;
            if (n < 8)
            {
                seen[n++] = value;
            }
        }
        if (stat & STAT_SLVPENDING)
        {
            if (((stat >> 9) & 3u) == 1u)
            {
                (void)I2C0->SLVDAT;
            }
            I2C0->SLVCTL = 1; /* SLVCONTINUE */
        }
        if (stat & STAT_MONIDLE)
        {
            I2C0->STAT = STAT_MONIDLE;
            PRINTF("monitor:");
            for (uint32_t i = 0; i < n; i++)
            {
                PRINTF(" %x", seen[i]);
            }
            PRINTF(" idle\r\n");
            n = 0;
            if (phase++ == 0)
            {
                I2C0->CFG = CFG_MONEN | CFG_SLVEN;
            }
        }
    }
}
