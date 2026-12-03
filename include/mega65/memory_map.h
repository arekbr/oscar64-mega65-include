#ifndef MEGA65_MEMORY_MAP_H
#define MEGA65_MEMORY_MAP_H

#include <c64/types.h>

#define M65_SYS_MAP_WINDOW 0x6000
#define M65_SYS_MAP_SIZE   0x2000

// Map CPU $6000-$7FFF to an 8 KiB-aligned Chip RAM page. This API assumes
// the native bank-zero SYS map with MAPL=$E000, MAPH=$8300 and both
// megabytes zero. Caller code, stack and working storage must stay out of
// the window. Keep IRQ disabled and restore the SYS map before KERNAL
// calls or returning to BASIC.
bool m65_map_sys_window(unsigned long physical_address);
void m65_map_sys_restore(void);

#pragma compile("memory_map.c")

#endif
