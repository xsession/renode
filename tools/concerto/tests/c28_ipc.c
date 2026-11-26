/* F28M35x dual-core test, C28 side (TI cl2000, EABI): booted to RAM by the M3 (entry word 0x0). Reads
 * the M3's value from S0, writes value + 1 next to it, tells the M3 through CTOMIPC flag 1 and
 * CTOMIPCDATAW, then toggles GPIO6 (owned through the M3's GPIOCSEL). */
#define S0 ((volatile unsigned int *)0xC000)
#define CTOMIPCSET (*(volatile unsigned long *)0x4E00)
#define CTOMIPCDATAW (*(volatile unsigned long *)0x4E14)
#define GPADIR (*(volatile unsigned long *)0x5F8A)
#define GPATOGGLE (*(volatile unsigned long *)0x5FC6)

volatile unsigned long toggles;

void main(void)
{
    volatile long d;
    S0[1] = S0[0] + 1;
    CTOMIPCDATAW = 0x00C28C28UL;
    CTOMIPCSET = 1;
    __asm(" EALLOW");
    GPADIR = 1UL << 6;
    __asm(" EDIS");
    for(;;) {
        GPATOGGLE = 1UL << 6;
        toggles++;
        for(d = 0; d < 1000; d++) {
        }
    }
}
