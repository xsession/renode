// TPM0 PWM through PwmOut on the RGB LED: green (PTB9, TPM0 CH2) 1 ms period at 75 % high (LED mostly off),
// blue (PTB10, TPM0 CH1) at 10 % high (LED mostly on). The runner checks the LEDs.
#include "mbed.h"

int main()
{
    PwmOut green(LED_GREEN);
    PwmOut blue(LED_BLUE);
    green.period_ms(1);
    green.write(0.75f);
    blue.write(0.10f);
    printf("MOD %u C2V %u C1V %u\r\n", (unsigned)TPM0->MOD, (unsigned)TPM0->CONTROLS[2].CnV, (unsigned)TPM0->CONTROLS[1].CnV);
    float g = green.read();
    printf("%s pwm\r\n", (g > 0.74f && g < 0.76f) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
