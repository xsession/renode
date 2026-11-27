// ADC0 through AnalogIn (A0 = PTB8, ADC0_SE11; the runner puts 1.65 V on it) and DAC0 through AnalogOut,
// read back on the ADC's internal DAC channel (AD23).
#include "mbed.h"

int main()
{
    AnalogIn ain(PTB8);
    unsigned v = ain.read_u16();
    printf("A0 0x%x\r\n", v);
    printf("%s analogin\r\n", (v >= 0x7F00 && v <= 0x8100) ? "PASS" : "FAIL");
    AnalogOut aout(PTB1);   // DAC0_OUT (shared with UART0 TX on the board)
    aout.write(0.25f);
    ADC0->CFG1 = (ADC0->CFG1 & ~ADC_CFG1_MODE_MASK) | ADC_CFG1_MODE(1);   // 12-bit
    ADC0->SC1[0] = ADC_SC1_ADCH(23);
    while(!(ADC0->SC1[0] & ADC_SC1_COCO_MASK)) {
    }
    unsigned d = ADC0->R[0];
    printf("DAC 0.25 -> ADC 0x%x\r\n", d);
    printf("%s analogout\r\n", (d >= 0x3F0 && d <= 0x410) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
