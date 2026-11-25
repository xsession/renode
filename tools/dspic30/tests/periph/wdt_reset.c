/* Watchdog: 2 ms period (PSA 1:1, PSB 1:1). The first run never clears it; after the WDT reset
 * RCON.WDTO is set and the firmware records it and then keeps clearing the watchdog. */
#include <xc.h>
_FOSC(CSW_FSCM_OFF & XT_PLL8);
_FWDT(WDT_ON & WDTPSA_1 & WDTPSB_1);
_FBORPOR(PBOR_OFF & PWRT_OFF & MCLR_EN);      /* blank silicon would be PWRT_64 */
volatile unsigned int r[4] __attribute__((address(0x0A00)));
int main(void)
{
    if(RCONbits.WDTO)
    {
        r[0] = 0xD06;  r[1] = RCON;
        for(;;) { __builtin_clrwdt(); r[2]++; }
    }
    r[3] = 0x1111;
    for(;;);
}
