#include <mega65/dma_memory.h>
#include <mega65/io.h>

#define RESULT ((volatile byte *)0x1600)
#define LIST_ADDR (*(volatile unsigned long *)0x1644)

#pragma region(main, 0x2080, 0x8000, , , {code, data, bss, heap, stack})

int main(void)
{
	io_select_mega65();
	// The test must depend on the job option, even if the global mode
	// was left enabled by the ROM.
	dmagic.mode &= (byte)~DMA_MODE_NOMBWRAP;

	RESULT[1] = dma_memory_fill(0x0000fffeUL, 0xa6, 5);
	RESULT[2] = dma_memory_copy(0x00010011UL, 0x00040101UL, 7);
	RESULT[3] = dma_memory_copy(0x080ffffeUL, 0x00010011UL, 7);
	RESULT[4] = dma_memory_copy(0x00001711UL, 0x080ffffeUL, 7);
	RESULT[5] = dma_memory_fill(0x08220000UL, 0x9e, 65537UL);
	RESULT[6] = dma_memory_copy(0x08640000UL, 0x08430000UL, 65537UL);

	RESULT[7] = dma_memory_fill(0x17a0UL, 0x6a, 0)
	         && dma_memory_copy(0x17a0UL, 0x17a1UL, 0)
	         && dma_memory_copy(0xffffffffUL, 0xffffffffUL, 0);
	RESULT[8] = dma_memory_fill(0x0001ffffUL, 0x6a, 2);
	RESULT[9] = dma_memory_copy(0x00010013UL, 0x00010011UL, 4)
	         || dma_memory_copy(0x00010011UL, 0x00010011UL, 1)
	         || dma_memory_copy(0x00010011UL, 0x00010012UL, 4);
	RESULT[10] = dma_memory_fill(0x17a0UL, 0x6a, 0xffffffffUL);
	RESULT[11] = dma_memory_fill(DMA_MEMORY_ATTIC_END - 1, 0x6a, 2);
	RESULT[12] = dma_memory_copy(0x17a0UL, 0x0003ffffUL, 2);
	RESULT[13] = dma_memory_copy(0x1733UL, 0x1730UL, 3);
	RESULT[14] = dma_memory_fill(DMA_MEMORY_ATTIC_END - 1, 0xeb, 1);
	RESULT[15] = dma_memory_fill(LIST_ADDR, 0xb9, 1);
	RESULT[16] = dma_memory_copy(0x17a0UL, LIST_ADDR, 1);
	RESULT[17] = dma_memory_fill(0x1741UL, 0x61, 1);

	RESULT[0] = 0x5a;
	for (;;)
		;
}
