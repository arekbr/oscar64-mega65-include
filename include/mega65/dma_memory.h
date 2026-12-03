#ifndef MEGA65_DMA_MEMORY_H
#define MEGA65_DMA_MEMORY_H

#include <mega65/dmagic.h>

#define DMA_MEMORY_ATTIC_START 0x08000000UL
#define DMA_MEMORY_ATTIC_END   0x08800000UL

// Synchronous, forward DMA copy and fill for physical RAM addresses.
// Each nonempty span must fit within $0000000-$001FFFF,
// $0040000-$005FFFF or $8000000-$87FFFFF (inclusive).
// Attic RAM requires a board equipped with the built-in 8 MiB region.
// The caller owns the buffers, including any effects of accessing
// reserved Chip RAM and its colour-memory window.
//
// Copy requires disjoint source and destination spans. An empty transfer
// always succeeds and touches neither buffer nor DMA. Invalid ranges,
// overlap or access to the private DMA work area return false before
// any DMA write. The count is in bytes and may exceed 64 KiB.
//
// Call in the MEGA65 I/O personality with this module's statically
// allocated list identity-mapped in RAM. The caller must exclusively own
// the DMA controller for the call (including any interrupt handlers).
// The call is non-reentrant and leaves the job-list registers clobbered.
bool dma_memory_copy(unsigned long dst, unsigned long src, unsigned long count);
bool dma_memory_fill(unsigned long dst, byte value, unsigned long count);

// Read the first 64 KiB of the cartridge window at physical $04000000
// into a RAM span. The caller manages cartridge presence and hardware
// bank selection. Uses the same DMA and destination contract as copy.
bool dma_memory_copy_cart(unsigned long dst, word offset, unsigned long count);

// Read the system ROM shadow at physical $020000–$03FFFF (for example
// the hardware's character ROM). Uses the same destination contract.
bool dma_memory_copy_rom(unsigned long dst, unsigned long src, unsigned long count);

#pragma compile("dma_memory.c")

#endif
