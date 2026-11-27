/*
 * PINT pattern match engine (UM10601 8.7.7). Channels 0-2 watch PIO0_8, PIO0_9, PIO0_10.
 *   term 1 (slices 0-1): PIO0_8 low AND PIO0_9 low   -> PIN_INT1
 *   term 2 (slice 2):    a sticky rising edge on PIO0_10 -> PIN_INT2
 *   slices 3-7: always 0 (slice 3), so the last term never matches
 * GPIO_INT_BMAT (any term) goes to PIO0_14 through the switch matrix. The test drives the pins from the
 * monitor; the program prints PMAT, the interrupt counts and the BMAT pin whenever one of them changes.
 */
#include "common_lpc8xx.h"

static volatile uint32_t irq1, irq2;

void PIN_INT1_IRQHandler(void)
{
    irq1++;
    NVIC_DisableIRQ(PIN_INT1_IRQn);
}

void PIN_INT2_IRQHandler(void)
{
    irq2++;
    NVIC_DisableIRQ(PIN_INT2_IRQn);
}

int main(void)
{
    board_start();
    SYSCON->PINTSEL[0] = 8;
    SYSCON->PINTSEL[1] = 9;
    SYSCON->PINTSEL[2] = 10;
    PINT->PMSRC = (0u << 8) | (1u << 11) | (2u << 14);
    PINT->PMCFG = (1u << 1) | (1u << 2)            /* terms end at slices 1 and 2 */
                | (5u << 8) | (5u << 11)          /* slices 0, 1: low level */
                | (1u << 14)                      /* slice 2: sticky rising edge */
                | (6u << 17);                     /* slice 3: always 0 */
    PINT->PMCTRL = 1;                             /* SEL_PMATCH */
    swm_assign(35, 14);                           /* GPIO_INT_BMAT on PIO0_14 */
    NVIC_EnableIRQ(PIN_INT1_IRQn);
    NVIC_EnableIRQ(PIN_INT2_IRQn);
    PRINTF("pattern match start PMAT=%x\r\n", PINT->PMCTRL >> 24);
    uint32_t last = 0xFFFFFFFFu;
    for (;;)
    {
        uint32_t now = (PINT->PMCTRL >> 24) | (irq1 << 8) | (irq2 << 12) | ((uint32_t)GPIO_PIN(14) << 16);
        if (now != last)
        {
            last = now;
            PRINTF("PMAT=%x irq1=%d irq2=%d BMAT=%d\r\n", now & 0xFF, irq1, irq2, GPIO_PIN(14));
        }
    }
}
