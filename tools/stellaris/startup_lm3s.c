/*
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 *
 * Start-up for building StellarisWare's examples/peripherals programs for an LM3S part: the vector table with
 * every interrupt a weak alias of a default handler, named as the examples name their handlers (Timer0AIntHandler,
 * SysTickIntHandler, CANIntHandler ...), so an example's handler lands in its vector. The reset handler copies
 * .data, clears .bss and calls main. The linker script is a board example's (symbols _etext, _data, _edata,
 * _bss, _ebss).
 */
#include <stdint.h>

extern int main(void);
extern uint32_t _etext, _data, _edata, _bss, _ebss;

static uint32_t stack[512] __attribute__((section(".bss")));

void ResetISR(void);
static void DefaultHandler(void) { for(;;) { } }

#define WEAK __attribute__((weak, alias("DefaultHandler")))
void NmiSR(void) WEAK;
void FaultISR(void) WEAK;
void MPUFaultHandler(void) WEAK;
void BusFaultHandler(void) WEAK;
void UsageFaultHandler(void) WEAK;
void SVCallHandler(void) WEAK;
void DebugMonHandler(void) WEAK;
void PendSVHandler(void) WEAK;
void SysTickIntHandler(void) WEAK;
void GPIOAIntHandler(void) WEAK;
void GPIOBIntHandler(void) WEAK;
void GPIOCIntHandler(void) WEAK;
void GPIODIntHandler(void) WEAK;
void GPIOEIntHandler(void) WEAK;
void UART0IntHandler(void) WEAK;
void UART1IntHandler(void) WEAK;
void SSI0IntHandler(void) WEAK;
void I2C0SlaveIntHandler(void) WEAK;
void PWMFaultIntHandler(void) WEAK;
void PWM0IntHandler(void) WEAK;
void PWM1IntHandler(void) WEAK;
void PWM2IntHandler(void) WEAK;
void QEI0IntHandler(void) WEAK;
void ADC0IntHandler(void) WEAK;
void ADC1IntHandler(void) WEAK;
void ADC2IntHandler(void) WEAK;
void ADC3IntHandler(void) WEAK;
void WatchdogIntHandler(void) WEAK;
void Timer0AIntHandler(void) WEAK;
void Timer0BIntHandler(void) WEAK;
void Timer1AIntHandler(void) WEAK;
void Timer1BIntHandler(void) WEAK;
void Timer2AIntHandler(void) WEAK;
void Timer2BIntHandler(void) WEAK;
void Comp0IntHandler(void) WEAK;
void Comp1IntHandler(void) WEAK;
void Comp2IntHandler(void) WEAK;
void SysCtlIntHandler(void) WEAK;
void FlashIntHandler(void) WEAK;
void GPIOFIntHandler(void) WEAK;
void GPIOGIntHandler(void) WEAK;
void GPIOHIntHandler(void) WEAK;
void UART2IntHandler(void) WEAK;
void SSI1IntHandler(void) WEAK;
void Timer3AIntHandler(void) WEAK;
void Timer3BIntHandler(void) WEAK;
void I2C1IntHandler(void) WEAK;
void QEI1IntHandler(void) WEAK;
void CANIntHandler(void) WEAK;
void CAN1IntHandler(void) WEAK;
void HibernateIntHandler(void) WEAK;

__attribute__((section(".isr_vector"), used))
void (* const g_pfnVectors[])(void) =
{
    (void (*)(void))((uint32_t)stack + sizeof(stack)),
    ResetISR, NmiSR, FaultISR, MPUFaultHandler, BusFaultHandler, UsageFaultHandler, 0, 0, 0, 0,
    SVCallHandler, DebugMonHandler, 0, PendSVHandler, SysTickIntHandler,
    GPIOAIntHandler, GPIOBIntHandler, GPIOCIntHandler, GPIODIntHandler, GPIOEIntHandler,
    UART0IntHandler, UART1IntHandler, SSI0IntHandler, I2C0SlaveIntHandler, PWMFaultIntHandler,
    PWM0IntHandler, PWM1IntHandler, PWM2IntHandler, QEI0IntHandler, ADC0IntHandler,
    ADC1IntHandler, ADC2IntHandler, ADC3IntHandler, WatchdogIntHandler, Timer0AIntHandler,
    Timer0BIntHandler, Timer1AIntHandler, Timer1BIntHandler, Timer2AIntHandler, Timer2BIntHandler,
    Comp0IntHandler, Comp1IntHandler, Comp2IntHandler, SysCtlIntHandler, FlashIntHandler,
    GPIOFIntHandler, GPIOGIntHandler, GPIOHIntHandler, UART2IntHandler, SSI1IntHandler,
    Timer3AIntHandler, Timer3BIntHandler, I2C1IntHandler, QEI1IntHandler, CANIntHandler,
    CAN1IntHandler, 0, 0, HibernateIntHandler,
};

/* the loops must not become memcpy / memset calls: the stack is in the .bss being cleared */
__attribute__((optimize("no-tree-loop-distribute-patterns")))
void ResetISR(void)
{
    uint32_t *source = &_etext;
    for(uint32_t *target = &_data; target < &_edata; )
    {
        *target++ = *source++;
    }
    for(uint32_t *target = &_bss; target < &_ebss; )
    {
        *target++ = 0;
    }
    main();
    for(;;)
    {
    }
}
