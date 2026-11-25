/* F2806x RAM layout for the peripheral tests (with F2806x_Headers_nonBIOS.cmd).
 * L0 C28x data, L1 CLA data (scratchpad, CLA .bss/.const), L3 CLA program, L4-L5 C28x code,
 * L6-L7 C28x data, L8 DMA buffers, message RAMs at 0x1480 / 0x1500. */
-stack 0x300
-heap 0x200
MEMORY
{
PAGE 0:
   CLAPROG : origin = 0x009000, length = 0x001000    /* L3 */
   RAMP    : origin = 0x00A000, length = 0x004000    /* L4-L5 */
PAGE 1:
   STACK   : origin = 0x000400, length = 0x000400    /* M1 */
   CLAMSGLO : origin = 0x001480, length = 0x000080   /* CLA to CPU */
   CLAMSGHI : origin = 0x001500, length = 0x000080   /* CPU to CLA */
   RAML0   : origin = 0x008000, length = 0x000800
   CLARAM0 : origin = 0x008800, length = 0x000400    /* L1 */
   CLARAM1 : origin = 0x008C00, length = 0x000400    /* L2 */
   RAMD    : origin = 0x00E000, length = 0x004000    /* L6-L7 */
   DMARAM  : origin = 0x012000, length = 0x002000    /* L8, reachable by the DMA */
}
SECTIONS
{
   .text     : > RAMP, PAGE = 0
   .cinit    : > RAMP, PAGE = 0
   .init_array : > RAMP, PAGE = 0
   .switch   : > RAMP, PAGE = 0
   .const    : > RAMD, PAGE = 1
   .bss      : > RAMD, PAGE = 1
   .data     : > RAMD, PAGE = 1
   .sysmem   : > RAMD, PAGE = 1
   .stack    : > STACK, PAGE = 1
   dmabuf    : > DMARAM, PAGE = 1
   Cla1Prog  : > CLAPROG, PAGE = 0
   .scratchpad : > CLARAM0, PAGE = 1
   .bss_cla  : > CLARAM0, PAGE = 1
   .const_cla : > CLARAM0, PAGE = 1
   Cla1ToCpuMsgRAM : > CLAMSGLO, PAGE = 1
   CpuToCla1MsgRAM : > CLAMSGHI, PAGE = 1
}
