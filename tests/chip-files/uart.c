/* vector table + polled transmit; MODE selects the UART type */
typedef volatile unsigned int R;
#define W(a) (*(R*)(a))
static void put(char c){
#if MODE==1   /* PL011 */
  while(W(U+0x18)&0x20); W(U)=c;
#elif MODE==2 /* 16550, word spaced */
  while(!(W(U+0x14)&0x20)); W(U)=c;
#elif MODE==3 /* K6x UART bytes */
  while(!(*(volatile unsigned char*)(U+4)&0x80)); *(volatile unsigned char*)(U+7)=c;
#elif MODE==4 /* LPC8xx */
  while(!(W(U+8)&4)); W(U+0x1C)=c;
#elif MODE==5 /* flexcomm usart */
  while(!(W(U+0xE04)&0x20)); W(U+0xE20)=c;
#elif MODE==6 /* LPUART */
  while(!(W(U+0x14)&(1<<23))); W(U+0x1C)=c;
#elif MODE==7 /* eUSCI */
  while(!(*(volatile unsigned short*)(U+0x1C)&2)); *(volatile unsigned short*)(U+0x0E)=c;
#elif MODE==8 /* nrf uarte */
  static char b; b=c; W(U+0x120)=0; W(U+0x544)=(unsigned)&b; W(U+0x548)=1; W(U+8)=1; while(!W(U+0x120));
#elif MODE==9 /* mspm0 */
  while(W(U+0x1108)&0x80); W(U+0x1120)=c;
#elif MODE==10 /* stm32f1 usart */
  while(!(W(U)&0x80)); W(U+4)=c;
#elif MODE==11 /* esp32 */
  W(U)=c;
#elif MODE==12 /* xmc usic */
  W(U+0x80)=c;
#elif MODE==13 /* max32655 */
  W(U+0x20)=c;
#elif MODE==14 /* stm32 f0/f3/f7/g0/g4/h7/l4/u5 usart */
  while(!(W(U+0x1C)&0x80)); W(U+0x28)=c;
#elif MODE==15 /* nRF54 UARTE (EasyDMA DMA.TX) */
  static char b; b=c; W(U+0x168)=0; W(U+0x73C)=(unsigned)&b; W(U+0x740)=1; W(U+0x50)=1; while(!W(U+0x168));
#elif MODE==18 /* Renesas RA SCI: SSR.TDRE +4, TDR +3 */
  while(!(*(volatile unsigned char*)(U+4)&0x80)); *(volatile unsigned char*)(U+3)=c;
#elif MODE==21 /* WinnerMicro W600 UART: FIFO_STATUS TX count +0x1C, TX window +0x20 */
  while(W(U+0x1C)&0x3F); *(volatile unsigned char*)(U+0x20)=c;
#endif
}
static void init(void){
#ifdef INIT
  INIT;
#endif
}
void start(void){ init(); const char*s="OK\n"; while(*s) put(*s++); for(;;); }
