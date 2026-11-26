/* F28M35x ADC test (M3 side, like the IPC test): the C28 converts ADC1 ADCINA0 and reports the result
 * in S0 word 1; the M3 also reads ADC1 result 0 through its own mapping at 0x50001600.
 * Based on the IPC test, M3 side (GNU Arm, no libraries): PLL to 150 MHz (M3 75 MHz), a value in
 * shared RAM S0, PA6 given to the C28, the C28 booted to RAM through the C-Boot ROM IPC command, then
 * wait for the C28's IPC flag 1 (interrupt CTOMIPC1) and report on UART0. */
#include <stdint.h>
#define HWREG(a) (*(volatile uint32_t *)(a))
#define HWREG16(a) (*(volatile uint16_t *)(a))

volatile uint32_t result[6];
volatile uint32_t ipcIrqs;

static void putc0(char c)
{
    while(HWREG(0x4000C018) & (1u << 5)) {
    }
    HWREG(0x4000C000) = (uint32_t)c;
}

static void puts0(const char *s)
{
    while(*s) {
        putc0(*s++);
    }
}

static void puthex(uint32_t v)
{
    for(int i = 28; i >= 0; i -= 4) {
        putc0("0123456789ABCDEF"[(v >> i) & 0xF]);
    }
}

void ctom1_isr(void)
{
    ipcIrqs++;
    HWREG(0x400FB700) = 1;          /* CTOMIPCACK flag 1 */
}

void default_isr(void)
{
    for(;;) {
    }
}

int main(void);
__attribute__((section(".entry"), naked)) void entry(void)
{
    __asm volatile("ldr sp, =0x20008000\n b main");
}

extern void (*const vectors[])(void);

int main(void)
{
    HWREG(0xE000ED08) = (uint32_t)vectors;  /* VTOR */
    HWREG(0x400FB980) = 0xA5A5A5A5;         /* MWRALLOW */
    HWREG(0x400FB804) = 15;                 /* SYSPLLMULT: 20 MHz x 15 / 2 = 150 MHz */
    HWREG(0x400FB800) = 3;                  /* SPLLEN, SPLLCLKEN */
    HWREG(0x400FB80C) = 0;                  /* SYSDIVSEL /1 */
    HWREG(0x400FB810) = 1;                  /* M3SSDIVSEL /2 */
    HWREG(0x400FE108) |= 1;                 /* RCGC2: GPIO A */
    HWREG(0x400FE104) |= 1;                 /* RCGC1: UART0 */
    HWREG(0x4000C030) = 0;
    HWREG(0x4000C024) = 40;                 /* 115200 at 75 MHz: 40.69 */
    HWREG(0x4000C028) = 44;
    HWREG(0x4000C02C) = 0x70;               /* 8N1, FIFO */
    HWREG(0x4000C030) = 0x301;

    HWREG16(0x20008000) = 0x1234;
    HWREG(0x40004534) = 1u << 6;            /* GPIOCSEL: PA6 belongs to the C28 */
    HWREG(0xE000E108) = 1u << (80 - 64);    /* NVIC: CTOMIPC1 */

    while((HWREG(0x400FB740) & 0xFFFF) != 2) {      /* CTOMIPCBOOTSTS: control system ready */
    }
    HWREG(0x400FB730) = 0x13;               /* MTOCIPCCOM: execute boot mode */
    HWREG(0x400FB744) = 1;                  /* MTOCIPCBOOTMODE: boot to RAM */
    HWREG(0x400FB708) = 0x80000001;         /* MTOCIPCSET */
    while(HWREG(0x400FB710) & 1) {          /* the C-Boot ROM acknowledges */
    }
    while(ipcIrqs == 0) {
    }
    result[0] = HWREG16(0x20008002);        /* the C28 wrote word 1 */
    result[1] = HWREG(0x400FB728);          /* CTOMIPCDATAW */
    result[2] = HWREG16(0x50001600);      /* ADC1 ADCRESULT0, M3 view */
    result[3] = HWREG(0x400FB718);          /* MIPCCOUNTERL */
    result[4] = 0x600D;
    puts0("M3: C28 says ");
    puthex(result[0]);
    puts0(" ");
    puthex(result[1]);
    puts0("\r\n");
    for(;;) {
    }
}

__attribute__((section(".vectors"), used)) void (*const vectors[16 + 96])(void) = {
    (void (*)(void))0x20008000, (void (*)(void))entry,
    [2 ... 16 + 95] = default_isr,
    [16 + 80] = ctom1_isr,
};
