import re,glob,os,sys
W=sys.argv[1]
structs={}
for f in sorted(glob.glob(W+'/*.h')):
    src=open(f).read()
    for m in re.finditer(r'struct\s+(\w+_REGS|\w+_REGS_\w+|\w+_MBOXES|\w+_MBOX|\w+_LAM_REGS|\w+_MOTS_REGS|\w+_MOTO_REGS)\s*\{(.*?)\};', src, re.S):
        fields=[]
        for line in m.group(2).split('\n'):
            line=re.sub(r'//.*','',line).strip()
            mm=re.match(r'(?:volatile\s+)?(?:union|struct)?\s*(\w+)\s+(\w+)(\[\w+\])?\s*;',line)
            if mm: fields.append(mm.group(2)+(mm.group(3) or ''))
        structs[m.group(1)]=(os.path.basename(f),fields)
c=['#include <stdio.h>','#include <stddef.h>','#include <stdint.h>','typedef uint64_t Uint64; typedef uint16_t Uint16; typedef uint32_t Uint32; typedef int16_t int16; typedef int32_t int32; typedef uint16_t uint16; typedef uint32_t uint32; typedef int16_t Int16; typedef int32_t Int32; typedef float float32; typedef long double float64;','#define cregister','#define interrupt','#define __interrupt']
for h in sorted(set(v[0] for v in structs.values())): c.append('#include "%s/%s"'%(W,h))
c.append('int main(void){')
for s,(h,fields) in structs.items():
    for fld in fields:
        n=fld.split('[')[0]
        c.append('printf("%s %s %%zu %%zu\\n", offsetof(struct %s,%s)/2, sizeof(((struct %s*)0)->%s)/2);'%(s,fld,s,n,s,n))
c.append('return 0;}')
open('dump.c','w').write('\n'.join(c))
