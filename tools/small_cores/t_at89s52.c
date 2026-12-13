/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
#include <8052.h>
#include <stdio.h>
__sfr __at(0xA6) WDTRST; __sfr __at(0x8E) AUXR; __sfr __at(0xC9) T2MOD;
volatile unsigned int t0,t2; volatile unsigned char ext,rxn,last,lo,nest; volatile __bit txdone;
int putchar(int c){ while(!txdone); txdone=0; SBUF=c; return c; }
void it0(void) __interrupt(1) { t0++; if(nest==1){ unsigned int i; nest=2; for(i=0;i<20000&&nest==2;i++); if(nest==3) lo=1; nest=0; } }
void ie0(void) __interrupt(0) __using(1) { ext++; if(nest==2) nest=3; }
void ser(void) __interrupt(4) { if(RI){ RI=0; last=SBUF; rxn++; } if(TI){ TI=0; txdone=1; } }
void it2(void) __interrupt(5) { TF2=0; t2++; }
__xdata __at(0x10) unsigned char xb;
void main(void){
  unsigned char r=PCON&0x10; unsigned int a,b; unsigned char i;
  TMOD=0x22; TH1=TL1=0xFD; SCON=0x50; PCON|=0; TR1=1; txdone=1; ES=1; EA=1;
  if(!r){ printf("WDT\r\n"); while(1); }
  PCON&=~0x10;
  TH0=TL0=0x9C;             /* 100 cycles */
  RCAP2H=0xFC; RCAP2L=0x67; TH2=0xFC; TL2=0x67;   /* 921 cycles: 1 ms */
  P1=0xFF; P1_0=0;
  TR0=1; TR2=1; ET0=1; ET2=1;
  while(t2<100);
  EA=0; a=t0; b=t2; EA=1; ET0=0;
  printf("T0=%u T2=%u\r\n",a,b);
  printf("P1=%x ",P1); P1_4=0; printf("P1=%x\r\n",P1); P1_4=1;
  xb=0x5A; printf("X=%x M=%u D=%u\r\n",xb,(unsigned)t2*0u+1234u*5u,60000u/7u);
  printf("READY\r\n"); while(rxn<3); printf("RX=%d %c\r\n",rxn,last);
  IT0=1; EX0=1; ET2=0; while(!ext); printf("EXT=%d\r\n",ext);
  /* nesting: INT0 above timer 0 */
  PX0=1; nest=1; ET0=1; while(nest==1); while(nest); ET0=0; printf("NEST=%d\r\n",lo);
  /* counter */
  TR0=0; TMOD=0x25; TH0=TL0=0; TR0=1; for(i=0;i<5;i++){ P3_4=0; P3_4=1; } printf("CNT=%d\r\n",TL0);
  while(!txdone); ext=0; IT0=0; printf("IDLE\r\n"); while(!txdone); EX0=0; IE0=0; IT0=1; IE0=0; EX0=1; PCON|=1; printf("WOKE=%d\r\n",ext);
  while(!txdone); IT0=0; ext=0; printf("PD\r\n"); while(!txdone); PCON|=2; EX0=0; printf("WOKE2=%d\r\n",ext!=0);
  while(!txdone); WDTRST=0x1E; WDTRST=0xE1; while(1);
}
