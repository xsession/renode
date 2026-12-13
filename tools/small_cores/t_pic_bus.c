/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* I2C and SPI master */
#include <xc.h>
#include <stdint.h>
#ifdef _18F4520
#pragma config OSC=HS, WDT=OFF, PBADEN=OFF, LVP=OFF, XINST=OFF
#define CON1 SSPCON1
#define LATBx0(v) LATB0=v
#else
#pragma config FOSC=HS, WDTE=OFF, PWRTE=OFF, BOREN=OFF, LVP=OFF
#define CON1 SSPCON
#define LATBx0(v) RB0=v
#endif
static void putch_(char c){ while(!TXIF); TXREG=c; }
static void hex(uint8_t v){ const char*h="0123456789ABCDEF"; putch_(h[v>>4]); putch_(h[v&15]); putch_(' '); }
static void w(void){ while(!SSPIF); SSPIF=0; }
static uint8_t wr(uint8_t v){ SSPBUF=v; w(); return ACKSTAT; }
void main(void){
    TRISC=0xBF&0xD7|0x18; TRISB=0xFE; PORTB=1; BRGH=1; SPBRG=129; SPEN=1; TXEN=1;
    TRISC=0x9C|0x18; SSPADD=49; SSPSTAT=0x80; CON1=0x28;
    SEN=1; w(); hex(wr(0xA0)); wr(0x00); wr(0x10); wr(0xCA); wr(0xFE); PEN=1; w(); for(uint16_t i=0;i<20000;i++) NOP();
    SEN=1; w(); wr(0xA0); wr(0x00); wr(0x10); RSEN=1; w(); hex(wr(0xA1)); RCEN=1; w(); hex(SSPBUF); ACKDT=0; ACKEN=1; w(); RCEN=1; w(); hex(SSPBUF); ACKDT=1; ACKEN=1; w(); PEN=1; w();
    SEN=1; w(); hex(wr(0x44)); PEN=1; w();
    CON1=0; TRISC=0x97; SSPSTAT=0x40; CON1=0x20; LATBx0(0); SSPBUF=0x9F; w(); (void)SSPBUF; for(uint8_t i=0;i<3;i++){ SSPBUF=0; w(); hex(SSPBUF);} LATBx0(1);
    putch_('\n'); while(1);
}
