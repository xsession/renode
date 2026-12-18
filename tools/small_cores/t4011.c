/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* dsPIC30F4011 test: UART1 hello and echo by RX interrupt, Timer1 / Timer2 interrupts (counted against each other),
 * INT0 (RE8), change notification CN2 (RB0), data EEPROM erase + write, motor-control PWM (read from the monitor),
 * QEI in x4 mode (the runner turns the encoder on RB4/RB5), OC1 PWM. Results as text on UART1 and in r[] at 0x0A00. */
#include <xc.h>
#include <libpic30.h>
_FOSC(CSW_FSCM_OFF & XT_PLL8);           /* 7.3728 MHz x 8 / 4: Fcy 14.7456 MHz */
_FWDT(WDT_OFF);
_FBORPOR(PBOR_OFF & PWRT_OFF & MCLR_EN);

volatile unsigned int r[16] __attribute__((address(0x0A00)));
unsigned int ee_word __attribute__((space(eedata), aligned(2))) = 0x1234;
volatile unsigned int t1, t2, rxn, rx, ext, cn;

static void putc1(char c) { while(U1STAbits.UTXBF); U1TXREG = c; }
static void puts1(const char *s) { while(*s) putc1(*s++); }
static void num(unsigned int v) { char b[6]; int i = 0; do b[i++] = '0' + v % 10; while(v /= 10); while(i) putc1(b[--i]); }
static void kv(const char *k, unsigned int v) { puts1(k); putc1('='); num(v); puts1("\r\n"); }
static unsigned int tbl_read(unsigned int page, unsigned int off) { TBLPAG = page; return __builtin_tblrdl(off); }
static void nvm_go(unsigned int op) { NVMCON = op; __builtin_write_NVM(); while(NVMCONbits.WR); }

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void) { IFS0bits.T1IF = 0; t1++; }
void __attribute__((interrupt, no_auto_psv)) _T2Interrupt(void) { IFS0bits.T2IF = 0; t2++; }
void __attribute__((interrupt, no_auto_psv)) _U1RXInterrupt(void) { IFS0bits.U1RXIF = 0; while(U1STAbits.URXDA) { rx = U1RXREG; rxn++; } }
void __attribute__((interrupt, no_auto_psv)) _INT0Interrupt(void) { IFS0bits.INT0IF = 0; ext++; }
void __attribute__((interrupt, no_auto_psv)) _CNInterrupt(void) { IFS0bits.CNIF = 0; (void)PORTB; cn++; }

int main(void)
{
    U1BRG = 95; U1MODE = 0x8000; U1STA = 0x0400;        /* 9600 baud: 14.7456 MHz / (16 * 96) */
    puts1("START\r\n");
    PR1 = 999; T1CON = 0x8000;                           /* every 1000 Tcy */
    PR2 = 1999; T2CON = 0x8000;                          /* every 2000 Tcy */
    IFS0bits.T1IF = 0; IEC0bits.T1IE = 1; IFS0bits.T2IF = 0; IEC0bits.T2IE = 1;
    __delay32(1474560);                                  /* 0.1 s */
    IEC0bits.T1IE = 0; IEC0bits.T2IE = 0;
    kv("T1", t1); kv("T2", t2);
    {   /* EEPROM: erase a word, write it, read back */
        unsigned int page = __builtin_tblpage(&ee_word), off = __builtin_tbloffset(&ee_word);
        kv("EE0", tbl_read(page, off));
        NVMADRU = page; NVMADR = off; nvm_go(0x4044);
        kv("EEERASED", tbl_read(page, off));
        TBLPAG = page; __builtin_tblwtl(off, 0xBEEF);
        NVMADRU = page; NVMADR = off; nvm_go(0x4004);
        kv("EE", tbl_read(page, off));
    }
    /* motor-control PWM: free running, PTPER 736 -> 14.7456e6 / 737 = 20007 Hz; PDC1 = 737 -> 50 % (PDC in Tcy/2) */
    PTPER = 736; PDC1 = 737; PDC2 = 368; PWMCON1 = 0x0777; PTCON = 0x8000;
    /* OC1 PWM on Timer2: PR2 1999, OC1RS 500 -> 25 % */
    PR2 = 1999; OC1RS = 500; OC1R = 500; OC1CON = 0x0006;
    puts1("PWM\r\n");
    /* QEI x4, MAXCNT 0xFFFF, counter reset by MAXCNT match */
    ADPCFG = 0xFFFF; MAXCNT = 0xFFFF; POSCNT = 0; QEICON = 0x0700;
    puts1("QEIREADY\r\n");
    while(POSCNT < 8);                                   /* the runner turns two full quadrature cycles */
    kv("POS", POSCNT); kv("UPDN", QEICONbits.UPDN);
    /* INT0 rising edge, CN2 = RB0 */
    INTCON2bits.INT0EP = 0; IFS0bits.INT0IF = 0; IEC0bits.INT0IE = 1;
    CNEN1 = 0x0004; (void)PORTB; IFS0bits.CNIF = 0; IEC0bits.CNIE = 1;
    IFS0bits.U1RXIF = 0; IEC0bits.U1RXIE = 1;
    puts1("READY\r\n");
    while(rxn < 5);
    kv("RX", rxn); kv("LAST", rx); kv("EXT", ext); kv("CN", cn);
    puts1("SLEEP\r\n"); while(!U1STAbits.TRMT);
    { unsigned int e = ext; Sleep(); Nop(); kv("WOKE", ext - e); }
    r[0] = 0xD0E;
    puts1("END\r\n");
    for(;;);
}
