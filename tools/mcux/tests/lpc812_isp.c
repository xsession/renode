/*
 * Reinvoke ISP (IAP command 57, UM10601 chapter 24). The program waits for 'i' on the console, then calls the
 * boot ROM, which does not return: USART0 now speaks the ISP protocol. The test plays the host: autobaud, unlock,
 * read the part ID, write a 16-byte Thumb program to SRAM and start it with G. That program writes 'Q' to the
 * USART0 transmit register.
 */
#include "common_lpc8xx.h"

typedef void (*iap_entry_t)(uint32_t *, uint32_t *);

int main(void)
{
    board_start();
    PRINTF("ISP test: send i\r\n");
    while (GETCHAR() != 'i')
    {
    }
    PRINTF("entering ISP\r\n");
    uint32_t command[5] = { 57 }, result[5];
    ((iap_entry_t)0x1FFF1FF1u)(command, result);
    PRINTF("ISP returned\r\n");
    for (;;)
    {
    }
}
