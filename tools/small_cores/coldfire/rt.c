/* Copyright (c) 2026 embeddyn contributors. This file is licensed under the MIT License. */
typedef unsigned long long u64; typedef long long i64; typedef unsigned int u32;
union w{u64 v; struct{u32 h,l;} s;};
u64 __lshrdi3(u64 a,int n){union w x;x.v=a; if(n>=32){x.s.l=x.s.h>>(n-32);x.s.h=0;}else if(n){x.s.l=x.s.l>>n|x.s.h<<(32-n);x.s.h>>=n;} return x.v;}
u64 __ashldi3(u64 a,int n){union w x;x.v=a; if(n>=32){x.s.h=x.s.l<<(n-32);x.s.l=0;}else if(n){x.s.h=x.s.h<<n|x.s.l>>(32-n);x.s.l<<=n;} return x.v;}
i64 __ashrdi3(i64 a,int n){union w x;x.v=a; if(n>=32){x.s.l=(int)x.s.h>>(n-32);x.s.h=(int)x.s.h>>31;}else if(n){x.s.l=x.s.l>>n|x.s.h<<(32-n);x.s.h=(int)x.s.h>>n;} return x.v;}
u64 __muldi3(u64 a,u64 b){union w x,y,r; x.v=a;y.v=b; u32 al=x.s.l&0xffff,ah=x.s.l>>16,bl=y.s.l&0xffff,bh=y.s.l>>16; u32 p=al*bl,q=ah*bl+(p>>16),m=al*bh+(q&0xffff); r.s.l=m<<16|(p&0xffff); r.s.h=ah*bh+(q>>16)+(m>>16)+x.s.h*y.s.l+x.s.l*y.s.h; return r.v;}
static u64 dm(u64 n,u64 d,u64*rem){union w q,r,x,y; q.v=0;r.v=0;x.v=n; for(int i=63;i>=0;i--){ r.v=r.v+r.v; u32 bit=i>=32?x.s.h>>(i-32)&1:x.s.l>>i&1; r.s.l|=bit; if(r.v>=d){r.v-=d; if(i>=32)q.s.h|=1u<<(i-32); else q.s.l|=1u<<i;} } *rem=r.v; return q.v;}
u64 __udivdi3(u64 a,u64 b){u64 r;return dm(a,b,&r);} u64 __umoddi3(u64 a,u64 b){u64 r;dm(a,b,&r);return r;}
void *memcpy(void*d,const void*s,unsigned n){char*a=d;const char*b=s;while(n--)*a++=*b++;return d;} void *memset(void*d,int c,unsigned n){char*a=d;while(n--)*a++=c;return d;}
