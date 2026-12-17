/* PIC16F887 and PIC16F690 test (after tools/small_cores/t_pic.c): hello on the EUSART (BRG16), Timer 0/1/2 by interrupt, ADC
   AN0, data EEPROM, CCP1 PWM, echo with the RX interrupt, INT pin, sleep and wake-up by INT, interrupt-on-change on RB4.
   Results as text lines. Internal oscillator at 8 MHz (OSCCON.IRCF = 111). */
#include <xc.h>
#include <stdint.h>
#if defined(_16F887)
#pragma config FOSC=INTRC_NOCLKOUT, WDTE=OFF, PWRTE=OFF, MCLRE=ON, CP=OFF, CPD=OFF, BOREN=OFF, IESO=OFF, FCMEN=OFF, LVP=OFF
#pragma config BOR4V=BOR40V, WRT=OFF
#elif defined(_16F690)
#pragma config FOSC=INTRCIO, WDTE=OFF, PWRTE=OFF, MCLRE=ON, CP=OFF, CPD=OFF, BOREN=OFF, IESO=OFF, FCMEN=OFF
#endif
#define _XTAL_FREQ 8000000UL
static void putch_(char c){ while(!TXIF); TXREG=c; }
static void puts_(const char*s){ while(*s) putch_(*s++); }
static void num(uint16_t v){ char b[6]; uint8_t i=0; do b[i++]='0'+v%10; while(v/=10); while(i) putch_(b[--i]); }
static void kv(const char*k,uint16_t v){ puts_(k); putch_('='); num(v); puts_("\r\n"); }
volatile uint16_t t0,t1,t2; volatile uint8_t rx,rxn,ext,ioc;
void __interrupt() isr(void)
{
    if(T0IF && T0IE){ T0IF=0; t0++; }
    if(TMR1IF && TMR1IE){ TMR1IF=0; t1++; }
    if(TMR2IF && TMR2IE){ TMR2IF=0; t2++; }
    if(RCIF && RCIE){ rx=RCREG; rxn++; }
    if(INTF && INTE){ INTF=0; ext++; }
#if defined(_16F887)
    if(RBIF && RBIE){ (void)PORTB; RBIF=0; ioc++; }
#else
    if(RABIF && RABIE){ (void)PORTB; RABIF=0; ioc++; }
#endif
}
void main(void){
    OSCCON=0x71;                                    /* 8 MHz internal */
    ANSEL=0x01; ANSELH=0;                           /* AN0 analog, the rest digital */
#if defined(_16F887)
    TRISC=0xBB;                                     /* RC6 TX, RC2 CCP1 outputs */
    TRISB=0xFF;
#else
    TRISB=0x7F; TRISC=0xDF;                         /* RB7 TX, RC5 CCP1 outputs */
#endif
    SPBRGH=0; SPBRG=207; BRG16=1; BRGH=1;           /* 9600 baud at 8 MHz */
    SPEN=1; CREN=1; TXEN=1;
    puts_("START\r\n");
    kv("OSC",OSCCON&0x70);
    OPTION_REG=(OPTION_REG&0xC0)|0x08|0x40; INTE=1; INTEDG=1;
    T1CON=0x01; PR2=99; T2CON=0x04|(1<<3);         /* 1:2 postscale */
    T0IE=1; TMR1IE=1; TMR2IE=1; RCIE=1; PEIE=1; GIE=1;
    __delay_ms(100);
    GIE=0; uint16_t a=t0,b=t1,c=t2; GIE=1; T0IE=0; TMR1IE=0;
    kv("T0",a); kv("T1",b); kv("T2",c);
#if defined(_16F887)
    ADCON1=0x80; ADCON0=0x81;                       /* right justified, VDD/VSS; Fosc/32, AN0, on */
#else
    ADCON1=0x20; ADCON0=0x81;                       /* Fosc/32; right justified, VDD, AN0, on */
#endif
    __delay_us(20); GO_nDONE=1; while(GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
    { uint8_t i,s=0; for(i=0;i<8;i++) eeprom_write(i,i*7+3); for(i=0;i<8;i++) s+=eeprom_read(i); kv("EE",s); }
    eeprom_write(255,90); kv("EE255",eeprom_read(255));
    TMR2IE=0; PR2=199; CCPR1L=50; CCP1CON=0x0C; T2CON=0x04; puts_("PWM\r\n"); __delay_ms(5);
    puts_("READY\r\n");
    while(rxn<5); kv("RX",rxn); kv("LAST",rx); kv("EXT",ext);
    while(!TRMT);
    puts_("SLEEP\r\n"); while(!TRMT); { uint8_t e=ext; SLEEP(); NOP(); NOP(); kv("WOKE",ext-e); }
    /* interrupt-on-change on RB4 */
    INTE=0; (void)PORTB;
#if defined(_16F887)
    IOCB=0x10; RBIF=0; RBIE=1;
#else
    IOCB=0x10; RABIF=0; RABIE=1;
#endif
    puts_("IOCREADY\r\n");
    while(ioc<2); kv("IOC",ioc);
    puts_("END\r\n"); while(1);
}
