/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* PIC16F1827 / PIC16F1829 test (after t_pic16b.c): hello on the EUSART, Timer 0/1/2/4 by interrupt, ADC, data EEPROM,
   CCP1 PWM, echo with the RX interrupt, INT pin, sleep and wake-up by INT, interrupt-on-change on RB4. Results as text. */
#include <xc.h>
#include <stdint.h>
#pragma config FOSC=INTOSC, WDTE=OFF, PWRTE=OFF, MCLRE=ON, CP=OFF, CPD=OFF, BOREN=OFF, CLKOUTEN=OFF, IESO=OFF, FCMEN=OFF
#pragma config WRT=OFF, PLLEN=OFF, STVREN=ON, BORV=LO, LVP=OFF
#define _XTAL_FREQ 16000000UL
static void putch_(char c){ while(!TXIF); TXREG=c; }
static void puts_(const char*s){ while(*s) putch_(*s++); }
static void num(uint16_t v){ char b[6]; uint8_t i=0; do b[i++]='0'+v%10; while(v/=10); while(i) putch_(b[--i]); }
static void kv(const char*k,uint16_t v){ puts_(k); putch_('='); num(v); puts_("\r\n"); }
volatile uint16_t t0,t1,t2,t4; volatile uint8_t rx,rxn,ext,ioc;
void __interrupt() isr(void)
{
    if(TMR0IF && TMR0IE){ TMR0IF=0; t0++; }
    if(TMR1IF && TMR1IE){ TMR1IF=0; t1++; }
    if(TMR2IF && TMR2IE){ TMR2IF=0; t2++; }
    if(TMR4IF && TMR4IE){ TMR4IF=0; t4++; }
    if(RCIF && RCIE){ rx=RCREG; rxn++; }
    if(INTF && INTE){ INTF=0; ext++; }
    if(IOCIF && IOCIE){ IOCBF=0; ioc++; }
}
void main(void){
    OSCCON=0x78;                                    /* IRCF 1111: 16 MHz HFINTOSC, SCS from CONFIG1 (INTOSC) */
#if defined(_16F1827)
    ANSELA=0x01; ANSELB=0;                          /* AN0 = RA0 */
    TRISB=0xF3;                                     /* RB2 TX, RB3 CCP1 outputs; RB1 RX, RB0 INT, RB4 inputs */
#else
    ANSELA=0; ANSELB=0; ANSELC=0x01;                /* AN4 = RC0 */
    TRISB=0x7F; TRISC=0xDF;                         /* RB7 TX, RC5 CCP1 outputs */
#endif
    SPBRGH=0x01; SPBRGL=0xA0; BRG16=1; BRGH=1;      /* 416: 9600 baud at 16 MHz */
    SPEN=1; CREN=1; TXEN=1;
    puts_("START\r\n");
    OPTION_REG=(OPTION_REG&0xC0)|0x08|0x40; INTE=1; /* Timer 0: Fosc/4, no prescaler; INT on the rising edge */
    T1CON=0x01; PR2=99; T2CON=0x04|(1<<3);         /* Timer 2: PR 99, 1:2 postscale */
    PR4=99; T4CON=0x04|(1<<3);                      /* Timer 4: the same */
    TMR0IE=1; TMR1IE=1; TMR2IE=1; TMR4IE=1; RCIE=1; PEIE=1; GIE=1;
    __delay_ms(100);
    GIE=0; uint16_t a=t0,b=t1,c=t2,d=t4; GIE=1; TMR0IE=0; TMR1IE=0; TMR4IE=0;
    kv("T0",a); kv("T1",b); kv("T2",c); kv("T4",d);
#if defined(_16F1827)
    ADCON0=(0<<2)|1;
#else
    ADCON0=(4<<2)|1;
#endif
    ADCON1=0xA0; __delay_us(20); GO_nDONE=1; while(GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
    { uint8_t i,s=0; for(i=0;i<8;i++) eeprom_write(i,i*7+3); for(i=0;i<8;i++) s+=eeprom_read(i); kv("EE",s); kv("EE255",eeprom_read(255)); }
    TMR2IE=0; PR2=99; CCPR1L=25; CCP1CON=0x0C; T2CON=0x04;   /* 25 %, 40 kHz */
    puts_("PWM\r\n");
    puts_("READY\r\n");
    while(rxn<5); kv("RX",rxn); kv("LAST",rx); kv("EXT",ext);
    while(!TRMT);
    puts_("SLEEP\r\n"); while(!TRMT); { uint8_t e=ext; SLEEP(); NOP(); NOP(); kv("WOKE",ext-e); }
    IOCBP=0x10; IOCBF=0; IOCIE=1;
    puts_("IOCREADY\r\n");
    __delay_ms(400);                                /* the runner raises RB4 low -> high once */
    kv("IOC",ioc);
    puts_("END\r\n"); while(1);
}
