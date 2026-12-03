#ifndef MEGA65_CARTRIDGE_H
#define MEGA65_CARTRIDGE_H

#include <mega65/dma_memory.h>

#define M65_CARTRIDGE_BANK_SIZE 0x1000

struct M65CartridgeWindow
{
	word address;
	byte bank_count;
	byte loaded;
};

// Select an image slot numbered 1..bank_count. Slot N is located at
// physical $04000000 + N * $1000. The destination window is CPU-visible
// identity-mapped RAM. It must not contain the switching routine, the DMA
// list or active stack. Any code resumed in the window must have identical
// bytes at its continuation address in both banks.
//
// Requires MEGA65 I/O, a compatible cartridge and exclusive DMA ownership.
// Initialize loaded to zero before the first call. On success it records
// the selected slot. Invalid arguments leave the window and loaded intact.
bool m65_cartridge_select(struct M65CartridgeWindow *window, byte bank);

#pragma compile("cartridge.c")

#endif
