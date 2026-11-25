/* F28069 peripheral tests: TI device headers (C2000Ware device_support/f2806x), results in
 * results[], done = 0xD0E, then ESTOP0. */
#pragma once
#include "F2806x_Device.h"

extern volatile Uint32 results[32];
extern volatile Uint16 done;

void sys_init_90mhz(void);
void pie_init(void);
void finish(void);
