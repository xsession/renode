/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
/* the same program on the PC and on the ColdFire: prints checksums of random integer work */
typedef unsigned int u32; typedef int i32; typedef unsigned long long u64; typedef long long i64; typedef unsigned short u16; typedef short i16; typedef signed char i8; typedef unsigned char u8;
extern void putstr(const char *); extern void puthex(u32);
static u32 seed=1; static u32 rnd(void){ seed^=seed<<13; seed^=seed>>17; seed^=seed<<5; u32 r=seed; switch(r>>29){case 0:return r&0xff;case 1:return (u32)-(i32)(r&0xff);case 2:return 0x80000000u;case 3:return r&0xffff;} return r; }
static u32 h; static void mix(u32 v){ h=(h<<5|h>>27)^v; h+=0x9e3779b9u; }
struct s{u8 a;u16 b;u32 c;i8 d;} ; static struct s arr[16]; static u8 raw[64];
__attribute__((noinline)) static int cmp(u32 a,u32 b){ return (a<b)|(a<=b)<<1|((i32)a<(i32)b)<<2|((i32)a<=(i32)b)<<3|(a==b)<<4|((u16)a<(u16)b)<<5|((i8)a>(i8)b)<<6|((i16)a>=(i16)b)<<7; }
static u32 sieve(void){ static u8 f[2000]; u32 n=0; for(u32 i=0;i<sizeof f;i++)f[i]=1; for(u32 i=2;i<sizeof f;i++) if(f[i]){n++; for(u32 j=i*i;j<sizeof f;j+=i)f[j]=0;} return n; }
void calc(void){
 for(int t=0;t<8;t++){ h=t; for(int i=0;i<500;i++){ u32 a=rnd(),b=rnd(),c=rnd(); int s=c&31; i32 sa=a,sb=b;
  mix(a+b);mix(a-b);mix(a*b);mix(a^b);mix((a&b)|(~c));mix(a<<s);mix(a>>s);mix(sa>>s);mix(cmp(a,b)); mix(a<<s|a>>((32-s)&31));
  if(b){mix(a/b);mix(a%b); if(!(a==0x80000000u&&b==0xffffffffu)){mix(sa/sb);mix(sa%sb);}}
  if((u16)b){mix((a&0x7fffffff)/(u16)b);mix((u16)a%(u16)b);mix((i16)a/(((i16)b)|1));}
  mix((u32)((i16)a*(i16)b));mix((u32)((u16)a*(u16)b));
  u64 q=(u64)a<<32|c, r=(u64)b<<32|a; mix(q+r);mix((q+r)>>32);mix((q-r)>>32);mix((u32)(q*r>>32));mix((u32)(q>>s));mix((u32)((i64)q>>(s+7)));mix(q<r);mix((i64)q<(i64)r);
  if(r>>20){mix(q/r);mix(q%r);}
  struct s*p=&arr[a&15]; p->a+=b;p->b^=c;p->c-=a;p->d=(i8)(p->d*3+b); mix(p->a+p->b+p->c+p->d); arr[b&15]=*p;
  raw[a&63]=b; *(u8*)&raw[c&63]^=a; u32 sum=0; for(int k=0;k<64;k+=3)sum=sum*31+raw[k]; mix(sum);
  mix(a&(1u<<s)); mix(a|(1u<<(b&31))); mix(a^(1u<<s)); mix(~a); mix(-a); mix(!a); mix((i16)a); mix((i8)b);
  switch(a&7){case 0:mix(1);break;case 1:mix(22);break;case 2:mix(333);break;case 3:mix(4);break;case 4:mix(55);break;case 5:mix(6);break;default:mix(7);}
 } puthex(h); putstr("\n"); }
 puthex(sieve()); putstr("\n");
}
