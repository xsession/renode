/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* PIC18F4550 and PIC18F45K22 test: hello on the UART(s), timers by interrupt, ADC, EEPROM, PWM, echo with RX interrupt,
   INT0, sleep and wake-up by INT0, RESET instruction (RCON.RI). Results as text lines. */
#include <xc.h>
#include <stdint.h>
#if (defined(_18F4550) || defined(_18F2550))
#pragma config FOSC=INTOSCIO_EC, WDT=OFF, MCLRE=ON, PBADEN=OFF, LVP=OFF, XINST=OFF, STVREN=ON, USBDIV=1, CPUDIV=OSC1_PLL2, PLLDIV=1, VREGEN=OFF
#define _XTAL_FREQ 8000000UL
#define TXFLAG TXIF
#define TXR TXREG
#define RXFLAG RCIF
#define RXIE RCIE
#define RXR RCREG
#define DONE TRMT
#elif defined(_18F45K22)
#pragma config FOSC=INTIO67, PLLCFG=OFF, PRICLKEN=ON, WDTEN=OFF, MCLRE=EXTMCLR, PBADEN=OFF, LVP=OFF, XINST=OFF, STVREN=ON, HFOFST=ON
#define _XTAL_FREQ 16000000UL
#define TXFLAG TX1IF
#define TXR TXREG1
#define RXFLAG RC1IF
#define RXIE RC1IE
#define RXR RCREG1
#define DONE TXSTA1bits.TRMT
#endif
static void ewr(uint8_t a,uint8_t v){ EEADR=a; EEDATA=v; EECON1=4; uint8_t g=GIE; GIE=0; EECON2=0x55; EECON2=0xAA; EECON1bits.WR=1; GIE=g; while(EECON1bits.WR); EECON1bits.WREN=0; }
static uint8_t erd(uint8_t a){ EEADR=a; EECON1=0; EECON1bits.RD=1; return EEDATA; }
static void putch_(char c){ while(!TXFLAG); TXR=c; }
static void puts_(const char*s){ while(*s) putch_(*s++); }
static void num(uint16_t v){ char b[6]; uint8_t i=0; do b[i++]='0'+v%10; while(v/=10); while(i) putch_(b[--i]); }
static void kv(const char*k,uint16_t v){ puts_(k); putch_('='); num(v); puts_("\r\n"); }
#ifdef _18F45K22
static void put2(char c){ while(!TX2IF); TXREG2=c; }
static void puts2(const char*s){ while(*s) put2(*s++); }
#endif
volatile uint16_t t0,t1,t2; volatile uint8_t rx,rxn,ext;
void __interrupt() isr(void)
{
    if(TMR0IF && TMR0IE){ TMR0IF=0; t0++; }
    if(TMR1IF && TMR1IE){ TMR1IF=0; t1++; }
    if(TMR2IF && TMR2IE){ TMR2IF=0; t2++; }
    if(RXFLAG && RXIE){ rx=RXR; rxn++; }
    if(INT0IF && INT0IE){ INT0IF=0; ext++; }
}
void main(void){
#if (defined(_18F4550) || defined(_18F2550))
    OSCCON=0x72; ADCON1=0x0E; TRISCbits.RC2=0; TRISCbits.RC6=0; TRISCbits.RC7=1; SPBRGH=0; BAUDCONbits.BRG16=1; TXSTAbits.BRGH=1; SPBRG=207; /* 9600 at 8 MHz */
    RCSTAbits.SPEN=1; RCSTAbits.CREN=1; TXSTAbits.TXEN=1;
#else
    OSCCON=0x72; ANSELA=0x01; ANSELB=0; ANSELC=0; ANSELD=0; TRISCbits.RC2=0; TRISCbits.RC6=0; TRISCbits.RC7=1; TRISDbits.RD6=0; TRISDbits.RD7=1;
    SPBRGH1=1; BAUDCON1bits.BRG16=1; TXSTA1bits.BRGH=1; SPBRG1=0xA0;  /* 416: 9600 at 16 MHz */
    RCSTA1bits.SPEN=1; RCSTA1bits.CREN=1; TXSTA1bits.TXEN=1;
    SPBRGH2=0; BAUDCON2bits.BRG16=0; TXSTA2bits.BRGH=1; SPBRG2=103;  /* 9600 at 16 MHz, 8-bit BRG */
    RCSTA2bits.SPEN=1; TXSTA2bits.TXEN=1;
    puts2("EUSART2 OK\r\n");
#endif
    puts_("START\r\n");
    T0CON=0xC8; INTCONbits.INT0IE=1; INTCON2bits.INTEDG0=1;
    T1CON=0x01; PR2=99; T2CON=0x04|(1<<3);
    TMR0IE=1; TMR1IE=1; TMR2IE=1; RXIE=1; PEIE=1; GIE=1;
    __delay_ms(100);
    GIE=0; uint16_t a=t0,b=t1,c=t2; GIE=1; TMR0IE=0; TMR1IE=0; TMR2IE=0;
    kv("T0",a); kv("T1",b); kv("T2",c);
#if (defined(_18F4550) || defined(_18F2550))
    ADCON0=0x01; ADCON2=0xA9;
#else
    ADCON0=0x01; ADCON1=0x00; ADCON2=0xA9;
#endif
    __delay_us(20); ADCON0bits.GO_nDONE=1; while(ADCON0bits.GO_nDONE); kv("ADC",(uint16_t)ADRESH<<8|ADRESL);
    { uint8_t i,s=0; for(i=0;i<8;i++) ewr(i,i*7+3); for(i=0;i<8;i++) s+=erd(i); kv("EE",s); ewr(255,0x5A); kv("EE255",erd(255)); }
    PR2=199; CCPR1L=50; CCP1CON=0x0C; T2CON=0x04; puts_("PWM\r\n");
    puts_("READY\r\n");
    while(rxn<5); kv("RX",rxn); kv("LAST",rx); kv("EXT",ext);
    while(!DONE);
    OSCCONbits.IDLEN=0;
    puts_("SLEEP\r\n"); while(!DONE); { uint8_t e=ext; SLEEP(); NOP(); NOP(); kv("WOKE",ext-e); }
    puts_("RST\r\n");
    if(RCONbits.RI){ while(!DONE); RESET(); }
    puts_("END\r\n"); while(1);
}
