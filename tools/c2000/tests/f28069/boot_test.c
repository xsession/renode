/* Boot test, linked to flash and started from reset (no PC set by the loader): reset vector ->
 * boot ROM InitBoot -> 0x3F7FF6 -> c_int00 -> main. First boot: call Device_cal (OTP 0x3D7C80),
 * then let the watchdog expire. Second boot (WDCR.WDFLAG = 1): record what was seen and stop. */
#include "common.h"

#define Device_cal ((void (*)(void))0x3D7C80)

void main(void)
{
    Uint16 wdflag = (SysCtrlRegs.WDCR >> 7) & 1;
    if(!wdflag) {
        EALLOW;
        SysCtrlRegs.PCLKCR0.bit.ADCENCLK = 1;
        (*Device_cal)();
        SysCtrlRegs.PCLKCR0.bit.ADCENCLK = 0;
        SysCtrlRegs.SCSR = 0;                    /* watchdog resets the device */
        SysCtrlRegs.WDCR = 0x0028;               /* enable, OSCCLK / 512 / 1 */
        EDIS;
        for(;;) {
        }
    }
    results[0] = wdflag;
    results[1] = SysCtrlRegs.SCSR;
    results[2] = *(volatile Uint16 *)0x3D7C80;   /* the stub instruction (LRETR) */
    EALLOW;
    SysCtrlRegs.WDCR = 0x00E8;                   /* clear WDFLAG, disable */
    EDIS;
    results[3] = (SysCtrlRegs.WDCR >> 7) & 1;
    finish();
}
