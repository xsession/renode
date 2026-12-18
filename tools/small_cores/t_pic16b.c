/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* PIC16F628A and PIC16F1459 test (after t_pic.c and t_pic16x.c): hello on the USART,
   Timer 0/1/2 by interrupt, ADC (PIC16F1459 AN4 = RC0; the 628A has none), data EEPROM (628A) or a flash row erase and
   write (1459: no EEPROM), PWM (CCP1 on RB3 / PWM1 on RC5), echo with the RX interrupt, INT pin, sleep and wake-up by
   INT, interrupt-on-change on RB4. Results as text lines. */
#include <xc.h>
#include <stdint.h>
#if defined(_16F628A)
#pragma config FOSC=INTOSCIO, WDTE=OFF, PWRTE=OFF, MCLRE=ON, BOREN=OFF, LVP=OFF, CPD=OFF, CP=OFF
#define _XTAL_FREQ 4000000UL
#else
#pragma config FOSC=INTOSC, WDTE=OFF, PWRTE=OFF, MCLRE=ON, CP=OFF, BOREN=OFF, CLKOUTEN=OFF, IESO=OFF, FCMEN=OFF
#pragma config WRT=OFF, CPUDIV=NOCLKDIV, USBLSCLK=48MHz, PLLMULT=3x, PLLEN=DISABLED, STVREN=ON, BORV=LO, LPBOR=OFF, LVP=OFF
#define _XTAL_FREQ 16000000UL
#endif
static void putch_(char c){ while(!TXIF); TXREG=c; }
static void puts_(const char*s){ while(*s) putch_(*s++); }
static void num(uint16_t v){ char b[6]; uint8_t i=0; do b[i++]='0'+v%10; while(v/=10); while(i) putch_(b[--i]); }
static void kv(const char*k,uint16_t v){ puts_(k); putch_('='); num(v); puts_("\r\n"); }
volatile uint16_t t0,t1,t2; volatile uint8_t rx,rxn,ext,ioc;
void __interrupt() isr(void)
{
    if(TMR0IF && TMR0IE){ TMR0IF=0; t0++; }
    if(TMR1IF && TMR1IE){ TMR1IF=0; t1++; }
    if(TMR2IF && TMR2IE){ TMR2IF=0; t2++; }
    if(RCIF && RCIE){ rx=RCREG; rxn++; }
    if(INTF && INTE){ INTF=0; ext++; }
#if defined(_16F628A)
    if(RBIF && RBIE){ (void)PORTB; RBIF=0; ioc++; }
#else
    if(IOCIF && IOCIE){ IOCBF=0; ioc++; }
#endif
}
#if !defined(_16F628A)
static void unlock(void){ uint8_t g=GIE; GIE=0; PMCON2=0x55; PMCON2=0xAA; PMCON1bits.WR=1; NOP(); NOP(); GIE=g; }
static uint16_t flash_read(uint16_t a){ PMADR=a; PMCON1bits.CFGS=0; PMCON1bits.RD=1; NOP(); NOP(); return PMDAT; }
#endif
void main(void){
#if defined(_16F628A)
    CMCON=0x07;                                     /* comparators off: RA0-RA3 digital */
    TRISB=0xF3;                                     /* RB2 TX, RB3 CCP1 outputs; RB1 RX, RB0 INT, RB4 inputs */
    BRGH=1; SPBRG=25;                               /* 9600 baud at 4 MHz */
#else
    OSCCON=0x3C;                                    /* 16 MHz HFINTOSC */
    ANSELA=0; ANSELB=0; ANSELC=0x01;                /* AN4 = RC0 analog */
    TRISB=0x7F; TRISC=0xDF;                         /* RB7 TX, RC5 PWM1 outputs */
    SPBRGH=0x01; SPBRGL=0xA0; BRG16=1; BRGH=1;      /* 9600 baud at 16 MHz */
#endif
    SPEN=1; CREN=1; TXEN=1;
    puts_("START\r\n");
    OPTION_REG=(OPTION_REG&0xC0)|0x08|0x40; INTE=1; INTEDG=1;   /* Timer 0: Fosc/4, no prescaler */
    T1CON=0x01; PR2=99; T2CON=0x04|(1<<3);         /* 1:2 postscale */
    TMR0IE=1; TMR1IE=1; TMR2IE=1; RCIE=1; PEIE=1; GIE=1;
    __delay_ms(100);
    GIE=0; uint16_t a=t0,b=t1,c=t2; GIE=1; TMR0IE=0; TMR1IE=0;
    kv("T0",a); kv("T1",b); kv("T2",c);
#if defined(_16F628A)
    { uint8_t i,s=0; for(i=0;i<8;i++) eeprom_write(i,i*7+3); for(i=0;i<8;i++) s+=eeprom_read(i); kv("EE",s); kv("EE127",eeprom_read(127)); }
    TMR2IE=0; PR2=99; CCPR1L=25; CCP1CON=0x0C; T2CON=0x04;  /* 25 %, 10 kHz */
#else
    ADCON0=(4<<2)|1; ADCON1=0xA0; __delay_us(20); GO_nDONE=1; while(GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
    {   /* erase the row at 0x1F80 and write 32 words */
        uint8_t i; uint16_t s=0;
        PMADR=0x1F80; PMCON1bits.CFGS=0; PMCON1bits.FREE=1; PMCON1bits.WREN=1; unlock(); PMCON1bits.FREE=0;
        kv("ERASED",flash_read(0x1F85));
        PMCON1bits.LWLO=1;
        for(i=0;i<32;i++){ PMADR=0x1F80+i; PMDAT=0x1000+i*3; if(i==31) PMCON1bits.LWLO=0; unlock(); }
        PMCON1bits.WREN=0;
        for(i=0;i<32;i++) s+=flash_read(0x1F80+i)-0x1000;
        kv("FLASH",s);                              /* 3 * (0 + ... + 31) = 1488 */
    }
    TMR2IE=0; PR2=99; PWM1DCH=25; PWM1DCL=0; PWM1CON=0xC0; T2CON=0x04;   /* 25 %, 40 kHz */
#endif
    puts_("PWM\r\n");
    puts_("READY\r\n");
    while(rxn<5); kv("RX",rxn); kv("LAST",rx); kv("EXT",ext);
    while(!TRMT);
    puts_("SLEEP\r\n"); while(!TRMT); { uint8_t e=ext; SLEEP(); NOP(); NOP(); kv("WOKE",ext-e); }
#if defined(_16F628A)
    (void)PORTB; RBIF=0; RBIE=1;
#else
    IOCBP=0x10; IOCBF=0; IOCIE=1;
#endif
    puts_("IOCREADY\r\n");
    __delay_ms(400);                                /* the runner toggles RB4 0.3 s and 0.35 s after the wake-up */
    kv("IOC",ioc);
    puts_("END\r\n"); while(1);
}
