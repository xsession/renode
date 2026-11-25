/* System-level features: power-up timer, DEVID, CodeGuard write protection, low-voltage detect,
 * OC fault input, fail-safe clock monitor, CAN error states, brown-out and MCLR resets.
 * Results in r[] at 0x0A00 (r[0] = step reached); periph_system.resc drives the stimuli. */
#include <xc.h>
#include <libpic30.h>
_FOSC(CSW_FSCM_ON & XT_PLL8);
_FWDT(WDT_OFF);
_FBORPOR(PBOR_ON & BORV_20 & PWRT_64 & MCLR_EN);
_FGS(GWRP_ON & CODE_PROT_OFF);
_FUID0(0x00A5);

volatile unsigned int r[24] __attribute__((address(0x0A00)));
volatile unsigned int lvdhits, oschits;
const unsigned int __attribute__((space(prog), aligned(64))) row[32] = { 0 };

void __attribute__((interrupt, no_auto_psv)) _LVDInterrupt(void) { lvdhits++; IFS2bits.LVDIF = 0; }
void __attribute__((interrupt, no_auto_psv)) _OscillatorFail(void) { oschits++; INTCON1bits.OSCFAIL = 0; }

int main(void)
{
    r[1] = RCON;                                   /* reset cause of this start */
    RCON = 0;
    r[0] = 1;

    /* DEVID / DEVREV */
    TBLPAG = 0xFF; r[3] = __builtin_tblrdl(0); r[4] = __builtin_tblrdl(2);
    TBLPAG = 0x80; r[15] = __builtin_tblrdl(0x05C0);     /* FUID0 */
    r[0] = 2;

    /* general segment write-protected: a row erase must fail with WRERR */
    NVMADRU = __builtin_tblpage(row); NVMADR = __builtin_tbloffset(row);
    NVMCON = 0x4041; __builtin_write_NVM(); while(NVMCONbits.WR);
    r[5] = NVMCON;
    r[0] = 3;

    /* low-voltage detect at 4.55 V (LVDL = 14) */
    IFS2bits.LVDIF = 0; IEC2bits.LVDIE = 1;
    RCONbits.LVDL = 14; RCONbits.LVDEN = 1;
    r[6] = RCON;
    while(!lvdhits);
    r[7] = lvdhits;
    r[0] = 4;

    /* OC1 PWM with fault input (OCFA = RB6) */
    TRISB = 0xFFFF; ADPCFG = 0xFFFF;
    PR2 = 99; OC1RS = 50; OC1R = 50; IFS0bits.OC1IF = 0; OC1CON = 0x0007; T2CON = 0x8000;
    while(!IFS0bits.OC1IF);
    r[8] = OC1CON;
    r[0] = 5;

    /* fail-safe clock monitor: oscillator-fail trap, switch to FRC */
    while(!oschits);
    r[9] = OSCCON; r[10] = oschits;
    r[0] = 6;

    /* CAN1 normal mode, error interrupt enabled; the script injects errors */
    C1CTRLbits.REQOP = 4; while(C1CTRLbits.OPMODE != 4);
    C1CTRLbits.REQOP = 0; while(C1CTRLbits.OPMODE != 0);
    C1INTE = 0x0020;
    C1TX0SID = 0x123 << 2 & 0xFC | (0x123 >> 6) << 11; C1TX0DLC = 1 << 3; C1TX0B1 = 0x55;
    r[0] = 7;
    for(;;) { r[12] = C1INTF; r[13] = C1EC; r[14] = C1TX0CON; }
}
