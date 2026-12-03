#include <mega65/dma_memory.h>
#include <mega65/io.h>
#include <mega65/vic4.h>

#define RESULT ((volatile byte *)0x1600)
#define BUFFER ((volatile byte *)0x1710)

// Place the test case's stack below the stub ROM's $A000-$BFFF window.
#pragma region(main, 0x2080, 0x8000, , , {code, data, bss, heap, stack})

int main(void)
{
	io_select_mega65();

	// Fill an odd number of bytes, transfer them to Attic RAM over
	// a megabyte boundary, then copy them back to ordinary Chip RAM.
	bool success = dma_memory_fill(0x1711UL, 0x4d, 5);
	success = dma_memory_copy(DMA_MEMORY_ATTIC_START + 0xffffeUL, 0x1711UL, 5) && success;
	success = dma_memory_copy(0x1718UL, DMA_MEMORY_ATTIC_START + 0xffffeUL, 5) && success;

	for (byte i = 0; i < 5; i++)
		RESULT[2 + i] = BUFFER[8 + i];
	RESULT[1] = success;
	vic4.color_border = success ? 5 : 2;
	RESULT[0] = 0x5a;
	for (;;)
		;
}
