/* GCC replacements for the TI-ARM-specific parts of controlSUITE MWare (tools/concerto/examples):
 * the C start-up (_c_int00 of TI's RTS), driverlib/cpu.c (TI inline assembly that returns with
 * "bx lr") and SysCtlDelay (TI assembler syntax), plus the linker symbols of the RAM-function copy. */
#include <stdint.h>
#include <string.h>

extern int main(void);
extern uint32_t __data_load__, __data_start__, __data_end__, __bss_start__, __bss_end__, __STACK_END;
extern void (*__init_array_start[])(void), (*__init_array_end[])(void);

void __attribute__((naked, noreturn)) _c_int00(void)
{
    __asm volatile("ldr r0, =__STACK_END\n mov sp, r0\n b _c_int00_c");
}

void __attribute__((noreturn, used)) _c_int00_c(void)
{
    memcpy(&__data_start__, &__data_load__, (char *)&__data_end__ - (char *)&__data_start__);
    memset(&__bss_start__, 0, (char *)&__bss_end__ - (char *)&__bss_start__);
    for(void (**f)(void) = __init_array_start; f < __init_array_end; f++)
        (*f)();
    main();
    for(;;);
}

unsigned long CPUcpsid(void)
{
    unsigned long r;
    __asm volatile("mrs %0, PRIMASK\n cpsid i" : "=r"(r) :: "memory");
    return r;
}

unsigned long CPUcpsie(void)
{
    unsigned long r;
    __asm volatile("mrs %0, PRIMASK\n cpsie i" : "=r"(r) :: "memory");
    return r;
}

unsigned long CPUprimask(void)
{
    unsigned long r;
    __asm volatile("mrs %0, PRIMASK" : "=r"(r));
    return r;
}

void CPUwfi(void) { __asm volatile("wfi"); }

void CPUbasepriSet(unsigned long v) { __asm volatile("msr BASEPRI, %0" :: "r"(v) : "memory"); }

unsigned long CPUbasepriGet(void)
{
    unsigned long r;
    __asm volatile("mrs %0, BASEPRI" : "=r"(r));
    return r;
}

/* three cycles per loop, as TI's version */
void __attribute__((naked)) SysCtlDelay(unsigned long ulCount)
{
    __asm volatile("1: subs r0, #1\n bne 1b\n bx lr");
}

/* newlib system call stubs that the examples' printf paths may pull in */
int _close(int f) { (void)f; return -1; }
int _lseek(int f, int o, int w) { (void)f; (void)o; (void)w; return 0; }
int _read(int f, char *p, int n) { (void)f; (void)p; (void)n; return 0; }
int _write(int f, char *p, int n) { (void)f; (void)p; return n; }
