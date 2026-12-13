/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
typedef volatile unsigned char vb; typedef volatile unsigned short vw; typedef volatile unsigned int vl;
#define M 0x10000000
#define B(x) (*(vb*)(M+(x)))
#define W(x) (*(vw*)(M+(x)))
#define L(x) (*(vl*)(M+(x)))
void calc(void);
volatile unsigned t1,t2,rxn,ext1,ext7,dman,swt,nest,last; unsigned char rx[8];
static void out(int c){ while(!(B(0x144)&4)); B(0x14C)=c; }
void putstr(const char*s){ while(*s){ if(*s=='\n')out('\r'); out(*s++);} }
void puthex(unsigned v){ for(int i=28;i>=0;i-=4) out("0123456789abcdef"[v>>i&15]); }
static void show(const char*n,unsigned v){ putstr(n); putstr("="); puthex(v); putstr(" "); }
#define ISR __attribute__((interrupt_handler))
ISR void h_t1(void){ B(0x111)=2; t1++; if(nest==1){ nest=2; for(int i=0;i<20000&&nest==2;i++); } }
ISR void h_t2(void){ B(0x131)=3; t2++; }
ISR void h_uart(void){ while(B(0x144)&1) rx[rxn++&7]=B(0x14C); }
ISR void h_dma(void){ last=B(0x210); B(0x210)=1; dman++; }
ISR void h_e1(void){ ext1++; B(0x37)|=2; }
ISR void h_e4(void){ if(nest==2)nest=3; B(0x37)|=0x10; }
ISR void h_swt(void){ swt++; B(0x43)=0x55; B(0x43)=0xAA; }
volatile unsigned exc[8]; 
void trap_c(unsigned*f){ exc[0]=f[0]; exc[1]=f[1]; exc[2]++; unsigned v=f[0]>>18&0xff; if(v==4||v==10||v==3||v==8) f[1]+=2; if(v==5) f[1]+=4; }
asm(".globl h_exc\nh_exc: lea -16(%sp),%sp\n movem.l %d0-%d1/%a0-%a1,(%sp)\n pea 16(%sp)\n jsr trap_c\n addq.l #4,%sp\n movem.l (%sp),%d0-%d1/%a0-%a1\n lea 16(%sp),%sp\n rte");
extern void h_exc(void);
static unsigned i2c_wait(void){ unsigned s; while(!((s=B(0x1EC))&2)); B(0x1EC)=0xFD&~2; return s; }
static const char msg[]="DMA!dma!0123456"; char dst[16] __attribute__((aligned(16)));
static int mac(int macsr,int acc,int x,int y,int kind){ int r,m; asm("move.l %0,%%macsr"::"d"(macsr)); asm("move.l %0,%%acc"::"d"(acc));
 switch(kind){case 0:asm("mac.l %0,%1"::"d"(x),"d"(y));break;case 1:asm("msac.l %0,%1"::"d"(x),"d"(y));break;case 2:asm("mac.w %0l,%1u"::"d"(x),"d"(y));break;case 3:asm("mac.l %0,%1,<<"::"d"(x),"d"(y));break;case 4:asm("mac.l %0,%1,>>"::"d"(x),"d"(y));break;}
 asm("move.l %%acc,%0":"=d"(r)); asm("move.l %%macsr,%0":"=d"(m)); puthex(r); putstr("/"); puthex(m); putstr(" "); return r; }
void cmain(void){
 B(0x158)=0; B(0x15C)=15; B(0x148)=0x10; B(0x140)=0x13; B(0x140)=7; B(0x148)=5; B(0x178)=1;
 show("RSR",B(0x40)); if(B(0x40)&0x20){ putstr("WATCHDOG\n"); for(;;); }
 calc();
 putstr("MAC "); mac(0,10,1000,-3,0); mac(0,10,1000,-3,1); mac(0,0,0x00031234,0x7fff0002,2); mac(0,1,3,5,3); mac(0,1,3,5,4); mac(0x80,0x7ffffff0,100,100,0); mac(0x80,0x80000000,100,100,1); mac(0x40,0xfffffff0u,1,0x20,0); mac(0x20,0,0x40000000,0x40000000,0); mac(0x20,0,0x00004000,0x40000000,2);
 { static int v[4]={1,2,3,4}, w[4]={5,6,7,8}; int r; asm("move.l #0,%%macsr\n move.l #0,%%acc\n move.l %1,%%a0\n move.l %2,%%a1\n move.l (%%a0)+,%%d0\n move.l (%%a1)+,%%d1\n mac.l %%d0,%%d1,(%%a0)+,%%d0\n move.l (%%a1)+,%%d1\n mac.l %%d0,%%d1,(%%a0)+,%%d0\n move.l (%%a1)+,%%d1\n mac.l %%d0,%%d1,(%%a0)+,%%d0\n move.l (%%a1)+,%%d1\n mac.l %%d0,%%d1\n move.l %%acc,%0":"=d"(r):"g"(v),"g"(w):"a0","a1","d0","d1"); puthex(r); putstr("\n"); }
 /* exceptions */
 asm(".word 0x4afc"); show("ILL",exc[0]); asm("divs.l %1,%0"::"d"(5),"d"(0)); show("DIV0",exc[0]>>18&255); /* handler leaves the pc: skip below */
 asm("trap #3"); show("TRAP",exc[0]>>18&255); asm(".word 0xd041"); show("ADDW",exc[0]>>18&255); asm(".word 0xc141"); show("EXG",exc[0]>>18&255); asm(".word 0xa07f"); show("A",exc[0]>>18&255); show("N",exc[2]);
 { unsigned sp; asm("move.l %%sp,%0":"=d"(sp)); asm("subq.l #2,%sp\n trap #4\n addq.l #2,%sp"); unsigned s2; asm("move.l %%sp,%0":"=d"(s2)); show("FMT",exc[0]>>28); show("SPOK",sp==s2); }
 putstr("\n");
 /* timers: timer 1 restart each 54000 clocks, level 4; timer 2 free run /16, reference */
 B(0x1C)=0x80|4<<2|1; B(0x1D)=0x80|3<<2; W(0x104)=53999; W(0x100)=0x001B; W(0x124)=33749; W(0x120)=0x003D; 
 W(0x36)=(unsigned short)~(1<<9|1<<10); asm("move.w #0x2000,%sr"); while(t1<100); asm("move.w #0x2700,%sr"); show("T1",t1); show("T2",t2); asm("move.w #0x2000,%sr");
 W(0x36)=0xFFFE; putstr("READY\n");
 B(0x1F)=5<<2; B(0x170)=64; B(0x154)=2; W(0x36)=(unsigned short)~(1<<12); while(rxn<3); B(0x154)=0; show("RX",rx[0]<<16|rx[1]<<8|rx[2]);
 B(0x14)=0x84; W(0x36)=0xFFFC; while(!ext1); show("EXT1",ext1);
 B(0x17)=0x90; B(0x1C)=0x80|2<<2; nest=1; W(0x36)=(unsigned short)~(1<<9|1<<4); while(nest<3); W(0x36)=0xFFFE; show("NEST",nest);
 
 B(0x1C)=0x80|4<<2; t1=0; W(0x36)=(unsigned short)~(1<<9); asm("stop #0x2000"); show("STOP",t1); W(0x36)=0xFFFE; putstr("\n");
 /* I2C: AT24C02 at 0x50 */
 { unsigned s; B(0x1E4)=0x1A; B(0x1E8)=0x80; B(0x1EC)=0; B(0x1E8)=0xB0; B(0x1F0)=0xA0; s=i2c_wait(); show("ACK",s&1);
   B(0x1F0)=0x10; i2c_wait(); B(0x1F0)=0xCA; i2c_wait(); B(0x1F0)=0xFE; i2c_wait(); B(0x1E8)=0x80; for(int i=0;i<200000;i++)asm("nop");
   B(0x1E8)=0xB0; B(0x1F0)=0xA0; i2c_wait(); B(0x1F0)=0x10; i2c_wait(); B(0x1E8)=0xB4; B(0x1F0)=0xA1; i2c_wait(); B(0x1E8)=0xA0; (void)B(0x1F0); i2c_wait();
   B(0x1E8)=0xA8; s=B(0x1F0)<<8; i2c_wait(); B(0x1E8)=0x80; s|=B(0x1F0); show("I2C",s);
   B(0x1E8)=0xB0; B(0x1F0)=0x44; s=i2c_wait(); B(0x1E8)=0x80; show("NAK",s&1); show("BUSY",B(0x1EC)>>5&1); }
 /* DMA */
 B(0x21)=6<<2; B(0x214)=65; L(0x200)=(unsigned)msg; L(0x204)=(unsigned)dst; W(0x20C)=16; W(0x36)=(unsigned short)~(1<<14); W(0x208)=0x8000|0x40|0x10|8|0|1; while(!dman); show("DMA",last); putstr(dst); putstr(" ");
 W(0x20C)=15; W(0x208)=0x8000|0x40|8|1; while(dman<2); show("CE",last);
 B(0x1C5)=0x0F; B(0x1C9)=0x05; show("PP",B(0x1C9));
 putstr("DOG\n"); while(!(B(0x144)&8)); B(0x41)=0x80|0x40|0x20; for(int i=0;i<3000;i++){B(0x43)=0x55;B(0x43)=0xAA;} for(;;); }
