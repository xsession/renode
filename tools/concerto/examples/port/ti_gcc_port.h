/* Force-included when building controlSUITE MWare sources with GNU Arm (tools/concerto/examples). */
#ifndef TI_GCC_PORT_H
#define TI_GCC_PORT_H
/* TI's interrupt keyword: Cortex-M handlers are ordinary functions */
#define interrupt
#define __interrupt
/* TI's "ramFuncSection": run from flash under GCC (the Renode flash is plain memory) */
#ifndef ramFuncSection
#define ramFuncSection ".text.ramfunc"
#endif
#endif
