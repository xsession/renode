/*
 * SCTimer input capture (UM10601 10.6). CTIN_0 is PIO0_8 (switch matrix). The unified 32-bit counter runs on
 * the system clock; event 0 is a rising edge on input 0 (COMBMODE IO), loads capture register 0 and interrupts.
 * The test gives PIO0_8 two rising edges 200 ms apart; the program prints both captures and their distance.
 */
#include "common_lpc8xx.h"

static volatile uint32_t captures[4];
static volatile uint32_t count;

void SCT0_IRQHandler(void)
{
    if (count < 4)
    {
        captures[count++] = SCT0->CAP[0];
    }
    SCT0->EVFLAG = 1;
}

int main(void)
{
    board_start();
    CLOCK_EnableClock(kCLOCK_Sct);
    swm_assign(23, 8);                            /* CTIN_0 on PIO0_8 */
    SCT0->CONFIG = 1;                             /* UNIFY */
    SCT0->REGMODE = 1;                            /* register 0 captures */
    SCT0->EV[0].STATE = 1;
    SCT0->EV[0].CTRL = (0u << 6) | (1u << 10) | (2u << 12);  /* IOSEL 0, IOCOND rise, COMBMODE IO */
    SCT0->CAPCTRL[0] = 1;                         /* event 0 loads CAP0 */
    SCT0->EVEN = 1;
    NVIC_EnableIRQ(SCT0_IRQn);
    PRINTF("SCT capture start INPUT=%x\r\n", SCT0->INPUT & 0x10001u);
    SCT0->CTRL &= ~(1u << 2);                     /* clear HALT_L */
    uint32_t shown = 0;
    for (;;)
    {
        if (count != shown)
        {
            shown = count;
            PRINTF("capture %d INPUT=%x\r\n", shown, SCT0->INPUT & 0x10001u);
            if (shown == 2)
            {
                uint32_t perMs = SystemCoreClock / 1000u;
                PRINTF("delta ms=%d\r\n", (captures[1] - captures[0] + perMs / 2u) / perMs);
            }
        }
    }
}
