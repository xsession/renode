/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* STM8S105K4 test (after tools/small_cores/t_stm8s003.c), register addresses from DS5855: UART2 at 0x5240 (RX interrupt 21),
   TIM4 1 ms interrupt (23), TIM2 20 kHz update interrupt (13), TIM3 PWM channel 1 on PD2 25 % at 1 kHz (read from the
   monitor), ADC1 channel 4, data EEPROM, EXTI port D (6), halt and wake-up. Results as text on UART2. */
#include <stdio.h>
#include <stdint.h>
#define R(a) (*(volatile uint8_t*)(a))
enum{PD=0x500F,T2=0x5300,T3=0x5320,T4=0x5340,U=0x5240};
volatile uint16_t t4,t2; volatile uint8_t ext,rx,last;
int putchar(int c){ while(!(R(U)&0x80)); R(U+1)=c; return c; }
void tim4(void) __interrupt(23){ R(T4+2)=0; t4++; }
void tim2(void) __interrupt(13){ R(T2+2)&=~1; t2++; }
void extd(void) __interrupt(6){ ext++; }
void urx(void) __interrupt(21){ last=R(U+1); rx++; }
void main(void){
  uint8_t i; uint16_t v,w;
  R(0x50C6)=0;                                       /* CKDIVR: 16 MHz */
  R(U+3)=0x0B; R(U+2)=0x08; R(U+5)=0x2C;              /* UART2: 115200, TEN REN RIEN */
  printf("START\r\n");
  R(T4+5)=7; R(T4+6)=124; R(T4+1)=1; R(T4)=1;         /* TIM4: /128, ARR 124: 1 kHz */
  R(T2+0x0C)=0; R(T2+0x0D)=0x03; R(T2+0x0E)=0x1F; R(T2+1)=1; R(T2)=1;   /* TIM2: /1, ARR 799: 20 kHz */
  R(T3+0x0A)=4; R(T3+0x0B)=0x03; R(T3+0x0C)=0xE7;   /* TIM3: /16, ARR 999: 1 kHz */
  R(T3+0x0D)=0; R(T3+0x0E)=250; R(T3+5)=0x68; R(T3+7)=0x01; R(T3+4)=1; R(T3)=0x81;  /* CH1 PWM1 25 % */
  __asm__("rim");
  while(t4<100); __asm__("sim"); v=t4; w=t2; __asm__("rim"); printf("T4=%u T2=%u\r\n",v,w);
  R(0x5400)=4; R(0x5402)=8; R(0x5401)=1; for(i=0;i<20;i++); R(0x5401)=1; while(!(R(0x5400)&0x80)); v=R(0x5405); v|=R(0x5404)<<8; printf("ADC=%u\r\n",v);
  R(0x5064)=0xAE; R(0x5064)=0x56; for(i=0;i<8;i++){ R(0x43F8+i)=i*7+1; while(!(R(0x505F)&4)); } v=0; for(i=0;i<8;i++) v+=R(0x43F8+i); printf("EE=%u\r\n",v);
  printf("READY\r\n"); while(rx<3); printf("RX=%u %c\r\n",rx,last);
  R(PD+3)|=0x08; __asm__("sim"); R(0x50A0)=0x80; R(PD+4)=0x08; __asm__("rim"); while(!ext); printf("EXT=%u\r\n",ext);  /* PD3 falling */
  R(T4)=0; R(T2)=0;
  while(!(R(U)&0x40)); ext=0; __asm__("halt"); printf("WOKE=%u\r\n",ext);
  printf("END\r\n"); while(1);
}
