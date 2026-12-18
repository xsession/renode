/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* PIC16F84A / PIC12F683 test without a UART: the results go to RAM at R (the runner reads them with sysbus ReadByte).
   R[0] = 0xA5 when done, R[1..2] Timer 0 overflows counted while the runner waits, R[3] INT count, R[4] pin-change count,
   R[5] EEPROM sum, R[6] EEPROM[last] erased, R[7] wakes by INT, R[8..9] T1, R[10..11] T2, R[12..13] ADC, R[14] step. */
#include <xc.h>
#include <stdint.h>
#if defined(_16F84A)
#pragma config FOSC=XT, WDTE=OFF, PWRTE=OFF, CP=OFF
#define _XTAL_FREQ 4000000UL
volatile uint8_t R[16] __at(0x30);
#define EELAST 63
#define PCIF RBIF
#define PCIE RBIE
#define PORTIN PORTB
#else
#pragma config FOSC=INTOSCIO, WDTE=OFF, PWRTE=OFF, MCLRE=ON, CP=OFF, CPD=OFF, BOREN=OFF, IESO=OFF, FCMEN=OFF
#define _XTAL_FREQ 8000000UL
volatile uint8_t R[16] __at(0x40);
#define EELAST 255
#define PCIF GPIF
#define PCIE GPIE
#define PORTIN GPIO
#endif
volatile uint16_t t0,t1,t2; volatile uint8_t ext,pc;
void __interrupt() isr(void)
{
    if(T0IF && T0IE){ T0IF=0; t0++; }
#if !defined(_16F84A)
    if(TMR1IF && TMR1IE){ TMR1IF=0; t1++; }
    if(TMR2IF && TMR2IE){ TMR2IF=0; t2++; }
#endif
    if(INTF && INTE){ INTF=0; ext++; }
    if(PCIF && PCIE){ (void)PORTIN; PCIF=0; pc++; }
}
static void put16(uint8_t i, uint16_t v){ R[i]=(uint8_t)v; R[i+1]=v>>8; }
void main(void){
    uint8_t i,s=0;
#if !defined(_16F84A)
    OSCCON=0x71;                                    /* IRCF 111: 8 MHz, SCS = internal */
    CMCON0=0x07; ANSEL=0x01; TRISIO=0x3F;           /* comparator off, AN0 analog, all inputs */
    IOC=0x10;                                       /* pin change on GP4 */
#endif
    R[14]=1;
    for(i=0;i<8;i++) eeprom_write(i,i*7+3); for(i=0;i<8;i++) s+=eeprom_read(i); R[5]=s; R[6]=eeprom_read(EELAST);
    R[14]=2;
    OPTION_REG=(OPTION_REG&0xC0)|0x08|0x40;         /* Timer 0: Fosc/4, no prescaler; INT on the rising edge */
    INTE=1; T0IE=1;
#if !defined(_16F84A)
    T1CON=0x01; PR2=99; T2CON=0x04|(1<<3); TMR1IE=1; TMR2IE=1; PEIE=1;
#endif
    GIE=1;
    __delay_ms(100);
    GIE=0; put16(1,t0); put16(8,t1); put16(10,t2); GIE=1;
#if !defined(_16F84A)
    TMR1IE=0; TMR2IE=0;
    ADCON0=0x81; __delay_us(20); GO_nDONE=1; while(GO_nDONE); put16(12,(uint16_t)ADRESH<<8|ADRESL);   /* right justified, AN0 */
#endif
    R[14]=3;
    while(ext<1);                                   /* the runner pulses INT */
    R[3]=ext; R[14]=4;
    { uint8_t e=ext; SLEEP(); NOP(); NOP(); R[7]=ext-e; }
    R[14]=5;
    (void)PORTIN; PCIF=0; PCIE=1;
    __delay_ms(200);                                /* the runner toggles the pin-change input high -> low -> high */
    R[4]=pc;
#if !defined(_16F84A)
    TRISIO=0x3B; PR2=99; CCPR1L=25; CCP1CON=0x0C; T2CON=0x04;   /* CCP1 on GP2: 25 %, 20 kHz at 8 MHz */
#endif
    R[0]=0xA5;
    while(1);
}
