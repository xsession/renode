/* F28M35x ADC test, C28 side: ADC1 SOC0 on ADCINA0, software forced, ADCINT1 on its EOC; the result
 * goes to S0 word 1, then CTOMIPC flag 1 tells the M3. */
#define ADC1 ((volatile unsigned int *)0x7100)
#define ADC1RESULT ((volatile unsigned int *)0x0B00)
#define S0 ((volatile unsigned int *)0xC000)
#define CTOMIPCSET (*(volatile unsigned long *)0x4E00)
#define CTOMIPCDATAW (*(volatile unsigned long *)0x4E14)

void main(void)
{
    __asm(" EALLOW");
    ADC1[0x00] = 0x40E4;        /* ADCCTL1: ADCENABLE, ADCPWDN, ADCBGPWD, ADCREFPWD, INTPULSEPOS */
    ADC1[0x20] = (0 << 6) | 6;  /* ADCSOC0CTL: CHSEL ADCINA0, ACQPS 6, software trigger */
    ADC1[0x08] = 0x0020;        /* INTSEL1N2: INT1E, INT1SEL = EOC0 */
    __asm(" EDIS");
    ADC1[0x1A] = 1;             /* ADCSOCFRC1: SOC0 */
    while(!(ADC1[0x04] & 1)) {  /* ADCINTFLG.ADCINT1 */
    }
    ADC1[0x05] = 1;
    S0[1] = ADC1RESULT[0];
    CTOMIPCDATAW = 0x00ADC1UL;
    CTOMIPCSET = 1;
    for(;;) {
    }
}
