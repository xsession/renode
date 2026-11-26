/* Bare-metal nRF51822 register test (CMSIS start-up from the nRF5 SDK's MDK: gcc_startup_nrf51.S, system_nrf51.c,
 * nrf51_xxac.ld): GPIO, TIMER0 compare interrupt, a PPI channel from TIMER1 COMPARE[0] to a GPIOTE task toggling
 * P0.21, RTC0, ADC (AIN2 = 0.6 V full scale on the 1.2 V bandgap), TEMP, RNG, ECB (FIPS-197 AES-128 vector), NVMC page
 * erase and write, UART. Results in r[], r[0] = last step. */
#include <stdint.h>
#include "nrf.h"

volatile uint32_t r[16];
volatile uint32_t timer_irqs;

void TIMER0_IRQHandler(void)
{
    NRF_TIMER0->EVENTS_COMPARE[0] = 0;
    timer_irqs++;
}

static uint8_t ecb[48] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff};

int main(void)
{
    /* 1: GPIO P0.22 output high, read back */
    NRF_GPIO->DIRSET = 1u << 22;
    NRF_GPIO->OUTSET = 1u << 22;
    NRF_GPIO->PIN_CNF[22] = 1;                          /* output, input connected */
    r[1] = (NRF_GPIO->IN >> 22) & 1;                    /* 1 */
    r[0] = 1;

    /* 2: TIMER0 1 MHz, compare 1000 with clear: three interrupts */
    NRF_TIMER0->PRESCALER = 4;
    NRF_TIMER0->BITMODE = 3;
    NRF_TIMER0->CC[0] = 1000;
    NRF_TIMER0->SHORTS = 1;
    NRF_TIMER0->INTENSET = 1u << 16;
    NVIC_EnableIRQ(TIMER0_IRQn);
    NRF_TIMER0->TASKS_START = 1;
    while(timer_irqs < 3)
        __WFE();
    NRF_TIMER0->TASKS_STOP = 1;
    r[2] = timer_irqs;                                  /* 3 */
    r[0] = 2;

    /* 3: PPI: TIMER1 COMPARE[0] -> GPIOTE OUT[0] toggles P0.21; 4 compares */
    NRF_GPIO->PIN_CNF[21] = 0;                          /* input buffer connected, so IN shows the pin */
    NRF_GPIOTE->CONFIG[0] = 3 | 21 << 8 | 3 << 16;     /* task, P0.21, toggle, init low */
    NRF_PPI->CH[0].EEP = (uint32_t)&NRF_TIMER1->EVENTS_COMPARE[0];
    NRF_PPI->CH[0].TEP = (uint32_t)&NRF_GPIOTE->TASKS_OUT[0];
    NRF_PPI->CHENSET = 1;
    NRF_TIMER1->PRESCALER = 4;
    NRF_TIMER1->CC[0] = 500;
    NRF_TIMER1->SHORTS = 1;
    NRF_TIMER1->TASKS_START = 1;
    while(NRF_TIMER1->EVENTS_COMPARE[0] == 0)
        ;
    uint32_t first = (NRF_GPIO->IN >> 21) & 1;
    NRF_TIMER1->EVENTS_COMPARE[0] = 0;
    while(NRF_TIMER1->EVENTS_COMPARE[0] == 0)
        ;
    uint32_t second = (NRF_GPIO->IN >> 21) & 1;
    NRF_TIMER1->TASKS_STOP = 1;
    r[3] = first << 1 | second;                         /* 0b10 */
    r[0] = 3;

    /* 4: RTC0 at 32768 / 33 Hz, counter after about 10 ms */
    NRF_CLOCK->TASKS_LFCLKSTART = 1;
    while(!NRF_CLOCK->EVENTS_LFCLKSTARTED)
        ;
    NRF_RTC0->PRESCALER = 32;
    NRF_RTC0->TASKS_START = 1;
    NRF_TIMER0->TASKS_CLEAR = 1;
    NRF_TIMER0->SHORTS = 0;
    NRF_TIMER0->CC[0] = 10000;
    NRF_TIMER0->INTENCLR = 1u << 16;
    NRF_TIMER0->EVENTS_COMPARE[0] = 0;
    NRF_TIMER0->TASKS_START = 1;
    while(!NRF_TIMER0->EVENTS_COMPARE[0])
        ;
    r[4] = NRF_RTC0->COUNTER;                           /* 9 or 10 */
    r[0] = 4;

    /* 5: ADC AIN2, 10 bit, full scale, VBG */
    NRF_ADC->ENABLE = 1;
    NRF_ADC->CONFIG = 2 | 0 << 2 | 0 << 5 | (1u << 2) << 8;
    NRF_ADC->TASKS_START = 1;
    while(!NRF_ADC->EVENTS_END)
        ;
    r[5] = NRF_ADC->RESULT;                             /* 0.6 / 1.2 x 1023: 512 */
    r[0] = 5;

    /* 6: TEMP (the script sets 30.25 C) */
    NRF_TEMP->TASKS_START = 1;
    while(!NRF_TEMP->EVENTS_DATARDY)
        ;
    r[6] = NRF_TEMP->TEMP;                              /* 121 */
    r[0] = 6;

    /* 7: RNG: two values */
    NRF_RNG->SHORTS = 1;
    NRF_RNG->TASKS_START = 1;
    while(!NRF_RNG->EVENTS_VALRDY)
        ;
    r[7] = NRF_RNG->VALUE <= 255;                       /* 1 */
    r[0] = 7;

    /* 8: ECB: AES-128(000102..0f, 00112233..ff) = 69c4e0d8 6a7b0430 d8cdb780 70b4c55a */
    NRF_ECB->ECBDATAPTR = (uint32_t)ecb;
    NRF_ECB->TASKS_STARTECB = 1;
    while(!NRF_ECB->EVENTS_ENDECB)
        ;
    r[8] = (uint32_t)ecb[32] << 24 | ecb[33] << 16 | ecb[34] << 8 | ecb[35];   /* 0x69C4E0D8 */
    r[0] = 8;

    /* 9: NVMC: erase the page at 0x3F000 and write a word */
    volatile uint32_t *page = (volatile uint32_t *)0x3F000;
    NRF_NVMC->CONFIG = 2;
    NRF_NVMC->ERASEPAGE = 0x3F000;
    while(!NRF_NVMC->READY)
        ;
    NRF_NVMC->CONFIG = 1;
    page[1] = 0xC0DE51A1;
    NRF_NVMC->CONFIG = 0;
    r[9] = page[0] == 0xFFFFFFFF && page[1] == 0xC0DE51A1;   /* 1 */
    r[0] = 9;

    /* 10: UART at 115200 on P0.9 */
    NRF_UART0->PSELTXD = 9;
    NRF_UART0->BAUDRATE = 0x01D7E000;
    NRF_UART0->ENABLE = 4;
    NRF_UART0->TASKS_STARTTX = 1;
    for(const char *s = "nRF51 OK\n"; *s; s++) {
        NRF_UART0->EVENTS_TXDRDY = 0;
        NRF_UART0->TXD = *s;
        while(!NRF_UART0->EVENTS_TXDRDY)
            ;
    }
    r[0] = 10;
    for(;;)
        __WFE();
}
