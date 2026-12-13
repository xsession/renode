/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* one program for all PICs with a UART: polled and interrupt driven peripherals, results as text */
#include <xc.h>
#include <stdint.h>
#if defined(_16F877A) || defined(_16F876A) || defined(_16F873A) || defined(_16F874A)
#pragma config FOSC=HS, WDTE=OFF, PWRTE=OFF, BOREN=OFF, LVP=OFF, CPD=OFF, WRT=OFF, CP=OFF
#define _XTAL_FREQ 20000000UL
#define CLASSIC 1
#elif defined(_12F1822) || defined(_16F1823)
#pragma config FOSC=INTOSC, WDTE=OFF, PWRTE=OFF, MCLRE=OFF, CP=OFF, CPD=OFF, BOREN=OFF, CLKOUTEN=OFF, IESO=OFF, FCMEN=OFF, WRT=OFF, PLLEN=ON, STVREN=ON, LVP=OFF
#define _XTAL_FREQ 32000000UL
#define ENH 1
#else
#pragma config OSC=INTIO67, WDT=OFF, MCLRE=ON, PBADEN=OFF, LVP=OFF, XINST=OFF, STVREN=ON
#define _XTAL_FREQ 8000000UL
#define P18 1
#endif
#ifdef P18
#define RIbit RCONbits.RI
#else
#define RIbit PCONbits.nRI
#endif
#ifdef P18
static void ewr(uint8_t a,uint8_t v){ EEADR=a; EEDATA=v; EECON1=4; uint8_t g=GIE; GIE=0; EECON2=0x55; EECON2=0xAA; WR=1; GIE=g; while(WR); WREN=0; }
static uint8_t erd(uint8_t a){ EEADR=a; EECON1=0; RD=1; return EEDATA; }
#endif
#ifdef P18
#define EW ewr
#define ER erd
#else
#define EW eeprom_write
#define ER eeprom_read
#endif
static void putch_(char c){ while(!TXIF); TXREG=c; }
static void puts_(const char*s){ while(*s) putch_(*s++); }
static void num(uint16_t v){ char b[6]; uint8_t i=0; do b[i++]='0'+v%10; while(v/=10); while(i) putch_(b[--i]); }
static void kv(const char*k,uint16_t v){ puts_(k); putch_('='); num(v); puts_("\r\n"); }
volatile uint16_t t0,t1,t2; volatile uint8_t rx,rxn,ext,cap;
#ifdef P18
void __interrupt() isr(void)
#else
void __interrupt() isr(void)
#endif
{
    if(TMR0IF && TMR0IE){ TMR0IF=0; t0++; }
    if(TMR1IF && TMR1IE){ TMR1IF=0; t1++; }
    if(TMR2IF && TMR2IE){ TMR2IF=0; t2++; }
    if(RCIF && RCIE){ rx=RCREG; rxn++; }
#ifdef P18
    if(INT0IF && INT0IE){ INT0IF=0; ext++; }
#else
    if(INTF && INTE){ INTF=0; ext++; }
#endif
}
void main(void){
#ifdef P18
    OSCCON=0x72; ADCON1=0x0E; TRISCbits.RC2=0; TRISCbits.RC6=1; TRISDbits.RD0=0; SPBRGH=0; BRG16=1; BRGH=1; SPBRG=207-0; /* 9600 */
#elif ENH
    OSCCON=0xF0; ANSELA=1; TRISA=0x1F; APFCON=0x01; SP1BRGH=3; SP1BRGL=0x40; BAUDCONbits.BRG16=1; TXSTAbits.BRGH=1;
#else
    ADCON1=0x8E; TRISC=0xBB; TRISD=0xFE; BRGH=1; SPBRG=129;
#endif
    SPEN=1; CREN=1; TXEN=1;
    puts_("START\r\n");
    /* timers by interrupt */
#ifdef P18
    T0CON=0xC8;                 /* 8 bit, no prescaler */
    INT0IE=1; INTEDG0=1;
#else
    OPTION_REG=(OPTION_REG&0xC0)|0x08|0x40; INTE=1; INTEDG=1;
#endif
    T1CON=0x01; PR2=99; T2CON=0x04|(1<<3);  /* 1:2 postscale */
    TMR0IE=1; TMR1IE=1; TMR2IE=1; RCIE=1; PEIE=1; GIE=1;
    __delay_ms(100);
    GIE=0; uint16_t a=t0,b=t1,c=t2; GIE=1; TMR0IE=0; TMR1IE=0;
    kv("T0",a); kv("T1",b); kv("T2",c);
    /* ADC */
#ifdef P18
    ADCON0=0x01; ADCON2=0xA9;
    __delay_us(20); GO_nDONE=1; while(GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
#elif ENH
    ADCON0=0x01; ADCON1=0xA0; __delay_us(20); GO_nDONE=1; while(GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
#else
    ADCON0=0x81; __delay_us(20); GO_nDONE=1; while(GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
#endif
    /* EEPROM */
    { uint8_t i,s=0; for(i=0;i<8;i++) EW(i,i*7+3); for(i=0;i<8;i++) s+=ER(i); kv("EE",s); }
    /* PWM: 25 % */
    TMR2IE=0; PR2=199; CCPR1L=50; CCP1CON=0x0C; T2CON=0x04; puts_("PWM\r\n"); __delay_ms(5);
    /* echo */
    puts_("READY\r\n");
    while(rxn<5); kv("RX",rxn); kv("LAST",rx); kv("EXT",ext);
    /* sleep until the pin interrupt */
    while(!TRMT);
#ifdef P18
    IDLEN=0;
#endif
    puts_("SLEEP\r\n"); while(!TRMT); { uint8_t e=ext; SLEEP(); NOP(); NOP(); kv("WOKE",ext-e); }
#ifndef CLASSIC
    puts_("RST\r\n"); 
    if(RIbit){ while(!TRMT); RESET(); }
    puts_("AFTER\r\n");
#endif
    puts_("END\r\n"); while(1);
}
