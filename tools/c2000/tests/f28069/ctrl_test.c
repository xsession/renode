/* Control peripherals: ePWM1 20 kHz 25 % with SOCA -> ADC SOC0 (ADCINA2) -> ADCINT1 and ET
 * interrupt every 3rd period; COMP1 vs DAC; eCAP1 (GPIO24) delta capture of script pulses;
 * eQEP1 position; ePWM2 one-shot trip by TZ1 (GPIO12). */
#include "common.h"

static volatile Uint32 pwm_isr, adc_isr, adc_last;

static interrupt void epwm1_isr(void)
{
    pwm_isr++;
    EPwm1Regs.ETCLR.bit.INT = 1;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP3;
}

static interrupt void adc1_isr(void)
{
    adc_isr++;
    adc_last = AdcResult.ADCRESULT0;
    AdcRegs.ADCINTFLGCLR.bit.ADCINT1 = 1;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;
}

int main(void)
{
    Uint32 t;
    sys_init_90mhz();
    pie_init();
    EALLOW;
    SysCtrlRegs.PCLKCR0.bit.TBCLKSYNC = 0;
    SysCtrlRegs.PCLKCR0.bit.ADCENCLK = 1;
    SysCtrlRegs.PCLKCR1.bit.EPWM1ENCLK = 1;
    SysCtrlRegs.PCLKCR1.bit.EPWM2ENCLK = 1;
    SysCtrlRegs.PCLKCR1.bit.ECAP1ENCLK = 1;
    SysCtrlRegs.PCLKCR1.bit.EQEP1ENCLK = 1;
    SysCtrlRegs.PCLKCR3.bit.COMP1ENCLK = 1;
    PieVectTable.EPWM1_INT = &epwm1_isr;
    PieVectTable.ADCINT1 = &adc1_isr;
    GpioCtrlRegs.GPAMUX1.bit.GPIO0 = 1;           /* EPWM1A */
    GpioCtrlRegs.GPAMUX1.bit.GPIO2 = 1;           /* EPWM2A */
    GpioCtrlRegs.GPAMUX1.bit.GPIO12 = 1;          /* TZ1 */
    GpioCtrlRegs.GPAMUX2.bit.GPIO24 = 1;          /* ECAP1 */
    GpioCtrlRegs.GPAMUX2.bit.GPIO20 = 1;          /* EQEP1A */
    GpioCtrlRegs.GPAMUX2.bit.GPIO21 = 1;          /* EQEP1B */
    /* ADC: power up, SOC0 on ePWM1 SOCA, ADCINA2, ADCINT1 on EOC0 */
    AdcRegs.ADCCTL1.all = 0x40E4;                 /* ADCENABLE, ADCPWDN, BGPWD, REFPWD, INTPULSEPOS */
    AdcRegs.ADCSOC0CTL.bit.TRIGSEL = 5;
    AdcRegs.ADCSOC0CTL.bit.CHSEL = 2;
    AdcRegs.ADCSOC0CTL.bit.ACQPS = 6;
    AdcRegs.INTSEL1N2.bit.INT1SEL = 0;
    AdcRegs.INTSEL1N2.bit.INT1E = 1;
    /* COMP1: DAC 512 (1.65 V) vs ADCINA2 */
    Comp1Regs.COMPCTL.bit.COMPDACEN = 1;
    Comp1Regs.COMPCTL.bit.COMPSOURCE = 0;
    Comp1Regs.DACVAL.bit.DACVAL = 512;
    /* ePWM2 one-shot trip on TZ1: force A low */
    EPwm2Regs.TZSEL.bit.OSHT1 = 1;
    EPwm2Regs.TZCTL.bit.TZA = 2;
    EDIS;

    EPwm1Regs.TBPRD = 4499;                       /* 90 MHz / 4500 = 20 kHz */
    EPwm1Regs.TBCTL.bit.HSPCLKDIV = 0;
    EPwm1Regs.TBCTL.bit.CLKDIV = 0;
    EPwm1Regs.TBCTL.bit.CTRMODE = 0;              /* up */
    EPwm1Regs.CMPA.half.CMPA = 1125;              /* 25 % */
    EPwm1Regs.AQCTLA.bit.ZRO = 2;                 /* set */
    EPwm1Regs.AQCTLA.bit.CAU = 1;                 /* clear */
    EPwm1Regs.ETSEL.bit.SOCAEN = 1;
    EPwm1Regs.ETSEL.bit.SOCASEL = 1;              /* CTR = 0 */
    EPwm1Regs.ETPS.bit.SOCAPRD = 1;
    EPwm1Regs.ETSEL.bit.INTSEL = 1;
    EPwm1Regs.ETSEL.bit.INTEN = 1;
    EPwm1Regs.ETPS.bit.INTPRD = 3;                /* every 3rd event */

    EPwm2Regs.TBPRD = 899;
    EPwm2Regs.TBCTL.bit.HSPCLKDIV = 0;
    EPwm2Regs.TBCTL.bit.CTRMODE = 0;
    EPwm2Regs.AQCTLA.bit.ZRO = 2;                 /* stays high until tripped */

    /* eCAP1: rising/falling, delta mode, continuous */
    ECap1Regs.ECCTL1.all = 0x01AA;                /* CAP1 rise, CAP2 fall, CAP3 rise, CAP4 fall; reset on each; CAPLDEN */
    ECap1Regs.ECCTL1.bit.CAP1POL = 0;
    ECap1Regs.ECCTL1.bit.CAP2POL = 1;
    ECap1Regs.ECCTL1.bit.CAP3POL = 0;
    ECap1Regs.ECCTL1.bit.CAP4POL = 1;
    ECap1Regs.ECCTL2.all = 0x0096;                /* continuous, wrap 4, TSCTRSTOP run */

    /* eQEP1 quadrature, max 999, enabled */
    EQep1Regs.QPOSMAX = 999;
    EQep1Regs.QEPCTL.bit.PCRM = 1;
    EQep1Regs.QEPCTL.bit.QPEN = 1;

    EALLOW;
    SysCtrlRegs.PCLKCR0.bit.TBCLKSYNC = 1;        /* start the time bases together */
    EDIS;
    PieCtrlRegs.PIEIER3.bit.INTx1 = 1;
    PieCtrlRegs.PIEIER1.bit.INTx1 = 1;
    IER |= M_INT1 | M_INT3;
    EINT;

    for(t = 0; t < 250000; t++) {                 /* about 20 ms of busy loop */
        if(done == 0x1234) {
            break;
        }
    }
    DINT;
    results[0] = pwm_isr;
    results[1] = adc_isr;
    results[2] = adc_last;
    results[3] = Comp1Regs.COMPSTS.bit.COMPSTS;
    results[4] = ECap1Regs.CAP1;
    results[5] = ECap1Regs.CAP2;
    results[6] = EQep1Regs.QPOSCNT;
    results[7] = EPwm2Regs.TZFLG.bit.OST | ((Uint32)GpioDataRegs.GPADAT.bit.GPIO2 << 4) | ((Uint32)GpioDataRegs.GPADAT.bit.GPIO0 << 8);
    finish();
    return 0;
}
