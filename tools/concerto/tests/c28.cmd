/* F28M35x C28 RAM layout for the tests: codestart at the RAM boot entry (word 0x0), stack in M1,
 * code in L0-L1, data in L2-L3. */
-stack 0x300
MEMORY
{
PAGE 0:
   BEGIN   : origin = 0x000000, length = 0x000002
   RAMP    : origin = 0x008000, length = 0x002000    /* L0-L1 */
PAGE 1:
   STACK   : origin = 0x000400, length = 0x000400    /* M1 */
   RAMD    : origin = 0x00A000, length = 0x002000    /* L2-L3 */
}
SECTIONS
{
   codestart : > BEGIN, PAGE = 0
   .text     : > RAMP, PAGE = 0
   .cinit    : > RAMP, PAGE = 0
   .init_array : > RAMP, PAGE = 0
   .switch   : > RAMP, PAGE = 0
   .const    : > RAMD, PAGE = 1
   .bss      : > RAMD, PAGE = 1
   .data     : > RAMD, PAGE = 1
   .sysmem   : > RAMD, PAGE = 1
   .stack    : > STACK, PAGE = 1
}
