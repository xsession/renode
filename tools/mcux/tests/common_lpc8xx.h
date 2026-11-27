/* Shared start-up of the LPC812 test programs: the hello_world board set-up (USART0 console at 9600). */
#include "fsl_device_registers.h"
#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "pin_mux.h"
#include "board.h"

#define SWM_PINASSIGN(n) (*(volatile uint32_t *)(0x4000C000u + 4u * (n)))
#define GPIO_PIN(n) (*(volatile uint8_t *)(0xA0000000u + (n)))

/* Movable function f (UM10601 table 64 order) to pin p. */
static inline void swm_assign(unsigned f, unsigned p)
{
    unsigned shift = 8u * (f % 4u);
    SWM_PINASSIGN(f / 4u) = (SWM_PINASSIGN(f / 4u) & ~(0xFFu << shift)) | (p << shift);
}

static inline void board_start(void)
{
    CLOCK_EnableClock(kCLOCK_Uart0);
    CLOCK_SetClkDivider(kCLOCK_DivUsartClk, 1U);
    BOARD_InitPins();
    BOARD_InitBootClocks();
    BOARD_InitDebugConsole();
    CLOCK_EnableClock(kCLOCK_Gpio0);
    CLOCK_EnableClock(kCLOCK_Swm);
}
