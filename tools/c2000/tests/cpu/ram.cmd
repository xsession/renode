/* F2806x RAM-only layout for the CPU tests (runs natively and in Renode). */
-stack 0x300
-heap 0x400
MEMORY
{
   M01   : origin = 0x000050, length = 0x0003B0
   STACK : origin = 0x000400, length = 0x000400
   LDATA : origin = 0x008000, length = 0x002000      /* L0-L3 */
   LPROG : origin = 0x00A000, length = 0x00A000      /* L4-L8 */
}
SECTIONS
{
   codestart : > LPROG
   .text     : > LPROG
   .cinit    : > LPROG
   .const    : > LDATA
   .init_array : > LPROG
   .switch   : > LPROG
   .bss      : > LDATA
   .data     : > LDATA
   .sysmem   : > LDATA
   .stack    : > STACK
   .reset    : > M01, TYPE = DSECT
}
