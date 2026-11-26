/* dsPIC33EP512GP806 CPU checks that sim30 cannot make (tools/dspic30/difftest.py --family 33e covers
 * the rest): four nested DO loops (DO stack), CP Wb,#lit8, CPBEQ/CPBNE/CPBGT/CPBLT, MUL to an
 * accumulator (integer and fractional), MOVPAG and the page registers, EDS write/read through
 * DSWPAG/DSRPAG page 1, PSV through DSRPAG >= 0x200 (compiler const data), table reads, and an
 * interrupt (Timer1) with the stack in RAM from 0x1000. Results in r[] at 0x1000-0x101F (the linker
 * keeps the stack above them); r[0] counts the finished steps (expected 12). */
#include <xc.h>
#include <stdint.h>
#pragma config FNOSC = FRC, IESO = OFF
#pragma config POSCMD = NONE, OSCIOFNC = ON, FCKSM = CSECMD
#pragma config FWDTEN = OFF
#pragma config JTAGEN = OFF
#pragma config FPWRT = PWR1

volatile uint16_t r[16] __attribute__((address(0x1000)));
volatile uint16_t t1Hits;
static const uint16_t table[4] = { 0x1111, 0x2222, 0xC0DE, 0x4444 };
__eds__ uint16_t edsWord __attribute__((eds, address(0x9000)));

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) { t1Hits++; IFS0bits.T1IF = 0; }

int main(void)
{
    uint16_t a, b;

    /* 1: four nested DO loops: 3 * 2 * 3 * 2 = 36 */
    __asm__ volatile(
        "clr w2\n"
        "do #2, 1f\n"
        "do #1, 2f\n"
        "do #2, 3f\n"
        "do #1, 4f\n"
        "inc w2, w2\n"
        "4: nop\n"
        "3: nop\n"
        "2: nop\n"
        "1: nop\n"
        "mov w2, %0\n" : "=r"(a) : : "w2");
    r[1] = a;
    r[0] = 1;

    /* 2: CP with an 8-bit literal: equal (Z, C), and below (N) */
    __asm__ volatile(
        "mov #200, w2\n"
        "cp w2, #200\n"
        "mov SR, %0\n"
        "mov #8, w2\n"
        "cp w2, #200\n"
        "mov SR, %1\n" : "=r"(a), "=r"(b) : : "w2");
    r[2] = (a & 0x000F) << 8 | (b & 0x000F);       /* expected 0x0308 */
    r[0] = 2;

    /* 3: compare and branch: each taken branch skips one bset */
    __asm__ volatile(
        "mov #5, w2\n"
        "mov #9, w3\n"
        "clr %0\n"
        "cpbne w2, w3, 1f\n"
        "bset %0, #0\n"
        "1: cpbeq w2, w3, 2f\n"
        "bset %0, #1\n"
        "2: cpbgt w3, w2, 3f\n"
        "bset %0, #2\n"
        "3: cpblt w2, w3, 4f\n"
        "bset %0, #3\n"
        "4: cpblt w3, w2, 5f\n"
        "bset %0, #4\n"
        "5: nop\n" : "=&r"(a) : : "w2", "w3");
    r[3] = a;                                      /* expected 0x0012 (bits 1 and 4) */
    r[0] = 3;

    /* 4: MUL.SS to ACCA, integer (CORCON.IF = 1) and fractional (IF = 0) */
    CORCONbits.IF = 1;
    __asm__ volatile("mov #-300, w4\n mov #1000, w5\n mul.ss w4, w5, A" : : : "w4", "w5");
    r[4] = ACCAL;                                  /* -300000 = 0xFFFB6C20: 0x6C20 */
    r[5] = ACCAH;                                  /* 0xFFFB */
    CORCONbits.IF = 0;
    __asm__ volatile("mov #0x4000, w4\n mov #0x4000, w5\n mul.ss w4, w5, B" : : : "w4", "w5");
    r[6] = ACCBH;                                  /* 0.5 * 0.5 = 0.25: 0x2000 */
    r[0] = 4;

    /* 5: MOVPAG and the page registers */
    __asm__ volatile("mov #0x00AB, w2\n movpag w2, TBLPAG" : : : "w2");
    a = TBLPAG;
    TBLPAG = 0;
    r[7] = a;                                      /* 0x00AB */
    r[0] = 5;

    /* 6: EDS page 1 (0x9000) through an __eds__ variable; afterwards DSRPAG is back at the PSV page of
     * the const data that the C startup selected (0x200: program memory 0x000000-0x007FFF) */
    edsWord = 0x5AA5;
    r[8] = edsWord;
    r[9] = DSRPAG;                                 /* 0x0200 */
    r[0] = 6;

    /* 7: compiler const data through PSV, with a run-time index */
    a = 2;
    r[10] = table[a];                              /* 0xC0DE */
    r[0] = 7;

    /* 8: table read of the same word */
    TBLPAG = __builtin_tblpage(table);
    r[11] = __builtin_tblrdl(__builtin_tbloffset(table) + 6);     /* 0x4444 */
    r[0] = 8;

    /* 9: stack: SPLIM, W15 in RAM from 0x1000 */
    __asm__ volatile("mov w15, %0" : "=r"(a));
    r[12] = a >= 0x1000 && a < 0x2000;
    r[0] = 9;

    /* 10: Timer1 interrupt: FRC 7.37 MHz, Fcy 3.685 MHz, period 1 ms */
    PR1 = 3685;
    T1CON = 0x8000;
    IPC0bits.T1IP = 3;
    IFS0bits.T1IF = 0;
    IEC0bits.T1IE = 1;
    while(t1Hits < 3);
    T1CON = 0;
    r[13] = t1Hits;                                /* 3 */
    r[0] = 10;

    /* 11: INTCON1 at 0x08C0 (NSTDIS) */
    INTCON1bits.NSTDIS = 1;
    r[14] = INTCON1 & 0x8000;                      /* 0x8000 */
    INTCON1bits.NSTDIS = 0;
    r[0] = 11;

    /* 12: REPEAT with a 15-bit count */
    __asm__ volatile("clr w2\n repeat #20000\n inc w2, w2\n mov w2, %0" : "=r"(a) : : "w2");
    r[15] = a;                                     /* 20001 = 0x4E21 */
    r[0] = 12;
    for(;;);
}
