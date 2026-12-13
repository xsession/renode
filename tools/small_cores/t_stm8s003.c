/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
#include <stdio.h>
#include <stdint.h>
#define R(a) (*(volatile uint8_t*)(a))
enum{PA=0x5000,PB=0x5005,PC=0x500A,PD=0x500F,T1=0x5250,T2=0x5300,T4=0x5340,U=0x5230,SP=0x5200,I=0x5210};
volatile uint16_t t4,t2,cap; volatile uint8_t ext,rx,last,eeprom_ok,awu,nest,lo;
int putchar(int c){ while(!(R(U)&0x80)); R(U+1)=c; return c; }
void tim4(void) __interrupt(23){ R(T4+4)=0; t4++; if(nest==1){ nest=2; while(t2!=0xFFFF&&nest==2); if(nest==3)lo=1; nest=0; } }
void tim2(void) __interrupt(13){ R(T2+4)&=~1; t2++; }
void cc2(void) __interrupt(14){ R(T2+4)&=~2; cap=R(0x5311)<<8; cap|=R(0x5312); }
void extd(void) __interrupt(6){ ext++; if(nest==2)nest=3; }
void urx(void) __interrupt(18){ last=R(U+1); rx++; }
void awui(void) __interrupt(1){ (void)R(0x50F0); awu++; }
void flashi(void) __interrupt(24){}
static uint8_t spi(uint8_t v){ while(!(R(SP+3)&2)); R(SP+4)=v; while(!(R(SP+3)&1)); return R(SP+4); }
static uint8_t i2c_addr(uint8_t a){ R(I+1)|=1; while(!(R(I+7)&1)); R(I+6)=a; while(!(R(I+7)&2)) if(R(I+8)&4){R(I+8)=0;R(I+1)|=2;return 0;} return 1; }
static void i2c_out(uint8_t v){ while(!(R(I+7)&0x80)); R(I+6)=v; }
static void i2c_write(uint8_t a,const uint8_t*p,uint8_t n){ if(!i2c_addr(a<<1)){printf("NAK ");return;} (void)R(I+9); while(n--) i2c_out(*p++); while(!(R(I+7)&4)); R(I+1)|=2; while(R(I+9)&2); }
static void i2c_read(uint8_t a,uint8_t*p,uint8_t n){ uint8_t i; R(I+1)|=4; i2c_addr(a<<1|1); if(n==1)R(I+1)&=~4; (void)R(I+9); if(n==1)R(I+1)|=2; for(i=0;i<n;i++){ while(!(R(I+7)&0x40)); if(i==n-2){R(I+1)&=~4;R(I+1)|=2;} p[i]=R(I+6);} while(R(I+9)&2); }
void main(void){
  uint8_t cause=R(0x50B3),i,b[8]; uint16_t v,w;
  R(0x50C6)=0;                     /* 16 MHz */
  R(U+3)=0x0B; R(U+2)=0x08; R(U+5)=0x2C;  /* 115200 */
  if(cause){ printf("RST=%x\r\n",cause); R(0x50B3)=cause; if(cause==2){ R(0x50D2)=0x7F; R(0x50D1)=0xFF; } while(1); }
  R(T4+7)=7; R(T4+8)=124; R(T4+3)=1; R(T4)=1;      /* 1 ms */
  R(T2+14)=0; R(0x530F)=0x03; R(0x5310)=0x1F; R(0x5313)=0; R(0x5314)=200; R(0x5308)=0x68; R(0x530A)=0x10; R(T2+6)=1; R(T2+4)=0; R(T2+3)=1; R(T2)=0x81; /* 20 kHz, ch2 25% */
  /* TIM1 ch3 on PC3: center aligned, 1 MHz count, 10 kHz */
  R(T1+16)=0; R(T1+17)=15; R(T1+18)=0; R(T1+19)=50; R(T1+25)=0; R(T1+26)=10; R(T1+10)=0x68; R(T1+13)=1; R(T1+29)=0x80; R(T1+7)=1; R(T1)=0x61;
  __asm__("rim");
  while(t4<100); __asm__("sim"); v=t4; w=t2; __asm__("rim"); printf("T4=%u T2=%u\r\n",v,w);
  R(PB+3)=0; printf("IDR=%x,%x\r\n",R(PD+1)&0x44,R(PC+1)&0x20);
  R(0x5400)=4; R(0x5402)=8; R(0x5401)=1; for(i=0;i<20;i++); R(0x5401)=1; while(!(R(0x5400)&0x80)); v=R(0x5405); v|=R(0x5404)<<8; printf("ADC=%u\r\n",v);
  R(0x5064)=0xAE; R(0x5064)=0x56; for(i=0;i<8;i++){ R(0x4000+i)=i*7+1; while(!(R(0x505F)&4)); } v=0; for(i=0;i<8;i++) v+=R(0x4000+i); printf("EE=%u\r\n",v);
  R(PA+2)=8; R(PA+3)=8; R(PA)=8; R(PC+2)|=0x60; R(PC+3)|=0x60; R(SP+1)=3; R(SP)=0x54; R(PA)=0; spi(0x9F); b[0]=spi(0); b[1]=spi(0); b[2]=spi(0); R(PA)=8; printf("SPI=%x %x %x\r\n",b[0],b[1],b[2]);
  R(I+2)=16; R(I+11)=80; R(I+13)=17; R(I)=1; b[0]=0x10; b[1]=0xCA; b[2]=0xFE; b[3]=0x42; i2c_write(0x50,b,4); for(v=0;v<30000;v++); i2c_write(0x50,b,1); b[0]=b[1]=b[2]=0; i2c_read(0x50,b,3); printf("I2C=%x %x %x ",b[0],b[1],b[2]); b[0]=0x11; i2c_write(0x50,b,1); i2c_read(0x50,b,1); printf("%x\r\n",b[0]); i2c_write(0x33,b,1); printf("\r\n");
  printf("READY\r\n"); while(rx<3); printf("RX=%u %c\r\n",rx,last);
  R(PD+3)|=4; __asm__("sim"); R(0x50A0)=0x80; R(PD+4)=4; __asm__("rim"); while(!ext); printf("EXT=%u\r\n",ext);
  __asm__("sim"); R(0x7F75)=0x3F; __asm__("rim"); nest=1; while(nest); printf("NEST=%u\r\n",lo);
  R(T4)=0; R(T2)=0; printf("M=%lu D=%u\r\n",(uint32_t)v*0+123456789UL*3,60001u/7u);
  while(!(R(U)&0x40)); ext=0; __asm__("halt"); printf("WOKE=%u\r\n",ext);
  while(!(R(U)&0x40)); R(0x50F1)=62; R(0x50F2)=9; R(0x50F0)=0x10; __asm__("halt"); printf("AWU=%u\r\n",awu); R(0x50F0)=0;
  while(!(R(U)&0x40)); R(0x50E0)=0xCC; R(0x50E0)=0x55; R(0x50E1)=0; R(0x50E2)=99; R(0x50E0)=0xAA; while(1);
}
