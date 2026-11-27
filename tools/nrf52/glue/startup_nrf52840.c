/*
 * Bare-metal start-up for running the nrfx samples outside Zephyr: vector table, data/bss set-up and the
 * routing of each interrupt to the nrfx driver handler that serves it (Zephyr does this with IRQ_CONNECT).
 * Shared instances (SPIM/SPIS/TWIM/TWIS 0-1, COMP/LPCOMP, ...) are dispatched by their ENABLE register.
 */
#include <stdint.h>
#include <nrf.h>

extern uint32_t __data_load__, __data_start__, __data_end__, __bss_start__, __bss_end__, __StackTop;
extern int main(void);
void SystemInit(void);

#define WEAK __attribute__((weak))
#define H(name) extern void name(void) WEAK;
#define CALL(name) do { if (name) { name(); return; } } while (0)

H(nrfx_power_clock_irq_handler)
H(nrfx_uarte_0_irq_handler) H(nrfx_uarte_1_irq_handler)
H(nrfx_spim_0_irq_handler) H(nrfx_spis_0_irq_handler) H(nrfx_twim_0_irq_handler) H(nrfx_twis_0_irq_handler)
H(nrfx_spim_1_irq_handler) H(nrfx_spis_1_irq_handler) H(nrfx_twim_1_irq_handler) H(nrfx_twis_1_irq_handler)
H(nrfx_spim_2_irq_handler) H(nrfx_spis_2_irq_handler) H(nrfx_spim_3_irq_handler)
H(nrfx_spi_0_irq_handler) H(nrfx_spi_1_irq_handler) H(nrfx_spi_2_irq_handler)
H(nrfx_twi_0_irq_handler) H(nrfx_twi_1_irq_handler)
H(nrfx_gpiote_0_irq_handler) H(nrfx_saadc_irq_handler)
H(nrfx_timer_0_irq_handler) H(nrfx_timer_1_irq_handler) H(nrfx_timer_2_irq_handler)
H(nrfx_timer_3_irq_handler) H(nrfx_timer_4_irq_handler)
H(nrfx_rtc_0_irq_handler) H(nrfx_rtc_1_irq_handler) H(nrfx_rtc_2_irq_handler)
H(nrfx_temp_irq_handler) H(nrfx_rng_irq_handler) H(nrfx_wdt_0_irq_handler)
H(nrfx_qdec_irq_handler) H(nrfx_qdec_0_irq_handler) H(nrfx_comp_irq_handler) H(nrfx_lpcomp_irq_handler)
H(nrfx_egu_0_irq_handler) H(nrfx_egu_1_irq_handler) H(nrfx_egu_2_irq_handler)
H(nrfx_egu_3_irq_handler) H(nrfx_egu_4_irq_handler) H(nrfx_egu_5_irq_handler)
H(nrfx_pwm_0_irq_handler) H(nrfx_pwm_1_irq_handler) H(nrfx_pwm_2_irq_handler) H(nrfx_pwm_3_irq_handler)
H(nrfx_pdm_irq_handler) H(nrfx_i2s_0_irq_handler) H(nrfx_usbd_irq_handler) H(nrfx_qspi_irq_handler)
H(nrfx_nfct_irq_handler)

static void unhandled(void) { for (;;) { } }

static void serial_dispatch(uint32_t enable, void (*spim)(void), void (*spis)(void), void (*twim)(void),
                            void (*twis)(void), void (*spi)(void), void (*twi)(void))
{
    void (*h)(void) = 0;
    switch (enable & 0xF) {
    case 1: h = spi; break;
    case 2: h = spis; break;
    case 5: h = twi; break;
    case 6: h = twim; break;
    case 7: h = spim; break;
    case 9: h = twis; break;
    }
    if (h) { h(); } else { unhandled(); }
}

void Reset_Handler(void)
{
    uint32_t *src = &__data_load__;
    for (uint32_t *dst = &__data_start__; dst < &__data_end__;) { *dst++ = *src++; }
    for (uint32_t *dst = &__bss_start__; dst < &__bss_end__;) { *dst++ = 0; }
    SystemInit();
    main();
    for (;;) { }
}

static void POWER_CLOCK_IRQHandler(void) { CALL(nrfx_power_clock_irq_handler); unhandled(); }
static void UARTE0_IRQHandler(void) { CALL(nrfx_uarte_0_irq_handler); unhandled(); }
static void SERIAL0_IRQHandler(void) { serial_dispatch(NRF_SPIM0->ENABLE, nrfx_spim_0_irq_handler, nrfx_spis_0_irq_handler, nrfx_twim_0_irq_handler, nrfx_twis_0_irq_handler, nrfx_spi_0_irq_handler, nrfx_twi_0_irq_handler); }
static void SERIAL1_IRQHandler(void) { serial_dispatch(NRF_SPIM1->ENABLE, nrfx_spim_1_irq_handler, nrfx_spis_1_irq_handler, nrfx_twim_1_irq_handler, nrfx_twis_1_irq_handler, nrfx_spi_1_irq_handler, nrfx_twi_1_irq_handler); }
static void SERIAL2_IRQHandler(void) { serial_dispatch(NRF_SPIM2->ENABLE, nrfx_spim_2_irq_handler, nrfx_spis_2_irq_handler, 0, 0, nrfx_spi_2_irq_handler, 0); }
static void GPIOTE_IRQHandler(void) { CALL(nrfx_gpiote_0_irq_handler); unhandled(); }
static void SAADC_IRQHandler(void) { CALL(nrfx_saadc_irq_handler); unhandled(); }
static void TIMER0_IRQHandler(void) { CALL(nrfx_timer_0_irq_handler); unhandled(); }
static void TIMER1_IRQHandler(void) { CALL(nrfx_timer_1_irq_handler); unhandled(); }
static void TIMER2_IRQHandler(void) { CALL(nrfx_timer_2_irq_handler); unhandled(); }
static void TIMER3_IRQHandler(void) { CALL(nrfx_timer_3_irq_handler); unhandled(); }
static void TIMER4_IRQHandler(void) { CALL(nrfx_timer_4_irq_handler); unhandled(); }
static void RTC0_IRQHandler(void) { CALL(nrfx_rtc_0_irq_handler); unhandled(); }
static void RTC1_IRQHandler(void) { CALL(nrfx_rtc_1_irq_handler); unhandled(); }
static void RTC2_IRQHandler(void) { CALL(nrfx_rtc_2_irq_handler); unhandled(); }
static void TEMP_IRQHandler(void) { CALL(nrfx_temp_irq_handler); unhandled(); }
static void RNG_IRQHandler(void) { CALL(nrfx_rng_irq_handler); unhandled(); }
static void WDT_IRQHandler(void) { CALL(nrfx_wdt_0_irq_handler); unhandled(); }
static void QDEC_IRQHandler(void) { CALL(nrfx_qdec_irq_handler); CALL(nrfx_qdec_0_irq_handler); unhandled(); }
static void COMP_IRQHandler(void) { if (NRF_COMP->ENABLE == 2) { CALL(nrfx_comp_irq_handler); } CALL(nrfx_lpcomp_irq_handler); unhandled(); }
static void EGU0_IRQHandler(void) { CALL(nrfx_egu_0_irq_handler); unhandled(); }
static void EGU1_IRQHandler(void) { CALL(nrfx_egu_1_irq_handler); unhandled(); }
static void EGU2_IRQHandler(void) { CALL(nrfx_egu_2_irq_handler); unhandled(); }
static void EGU3_IRQHandler(void) { CALL(nrfx_egu_3_irq_handler); unhandled(); }
static void EGU4_IRQHandler(void) { CALL(nrfx_egu_4_irq_handler); unhandled(); }
static void EGU5_IRQHandler(void) { CALL(nrfx_egu_5_irq_handler); unhandled(); }
static void PWM0_IRQHandler(void) { CALL(nrfx_pwm_0_irq_handler); unhandled(); }
static void PWM1_IRQHandler(void) { CALL(nrfx_pwm_1_irq_handler); unhandled(); }
static void PWM2_IRQHandler(void) { CALL(nrfx_pwm_2_irq_handler); unhandled(); }
static void PWM3_IRQHandler(void) { CALL(nrfx_pwm_3_irq_handler); unhandled(); }
static void PDM_IRQHandler(void) { CALL(nrfx_pdm_irq_handler); unhandled(); }
static void I2S_IRQHandler(void) { CALL(nrfx_i2s_0_irq_handler); unhandled(); }
static void USBD_IRQHandler(void) { CALL(nrfx_usbd_irq_handler); unhandled(); }
static void UARTE1_IRQHandler(void) { CALL(nrfx_uarte_1_irq_handler); unhandled(); }
static void QSPI_IRQHandler(void) { CALL(nrfx_qspi_irq_handler); unhandled(); }
static void SPIM3_IRQHandler(void) { CALL(nrfx_spim_3_irq_handler); unhandled(); }
static void NFCT_IRQHandler(void) { CALL(nrfx_nfct_irq_handler); unhandled(); }

__attribute__((section(".isr_vector"), used))
void (*const vectors[16 + 48])(void) = {
    (void (*)(void))&__StackTop, Reset_Handler, unhandled, unhandled, unhandled, unhandled, unhandled, 0, 0, 0, 0,
    unhandled, unhandled, 0, unhandled, unhandled,
    [16 + 0] = POWER_CLOCK_IRQHandler, [16 + 1] = unhandled, [16 + 2] = UARTE0_IRQHandler,
    [16 + 3] = SERIAL0_IRQHandler, [16 + 4] = SERIAL1_IRQHandler, [16 + 5] = NFCT_IRQHandler,
    [16 + 6] = GPIOTE_IRQHandler, [16 + 7] = SAADC_IRQHandler, [16 + 8] = TIMER0_IRQHandler,
    [16 + 9] = TIMER1_IRQHandler, [16 + 10] = TIMER2_IRQHandler, [16 + 11] = RTC0_IRQHandler,
    [16 + 12] = TEMP_IRQHandler, [16 + 13] = RNG_IRQHandler, [16 + 14] = unhandled, [16 + 15] = unhandled,
    [16 + 16] = WDT_IRQHandler, [16 + 17] = RTC1_IRQHandler, [16 + 18] = QDEC_IRQHandler,
    [16 + 19] = COMP_IRQHandler, [16 + 20] = EGU0_IRQHandler, [16 + 21] = EGU1_IRQHandler,
    [16 + 22] = EGU2_IRQHandler, [16 + 23] = EGU3_IRQHandler, [16 + 24] = EGU4_IRQHandler,
    [16 + 25] = EGU5_IRQHandler, [16 + 26] = TIMER3_IRQHandler, [16 + 27] = TIMER4_IRQHandler,
    [16 + 28] = PWM0_IRQHandler, [16 + 29] = PDM_IRQHandler, [16 + 32] = unhandled,
    [16 + 33] = PWM1_IRQHandler, [16 + 34] = PWM2_IRQHandler, [16 + 35] = SERIAL2_IRQHandler,
    [16 + 36] = RTC2_IRQHandler, [16 + 37] = I2S_IRQHandler, [16 + 38] = unhandled,
    [16 + 39] = USBD_IRQHandler, [16 + 40] = UARTE1_IRQHandler, [16 + 41] = QSPI_IRQHandler,
    [16 + 42] = unhandled, [16 + 45] = PWM3_IRQHandler, [16 + 47] = SPIM3_IRQHandler,
};
