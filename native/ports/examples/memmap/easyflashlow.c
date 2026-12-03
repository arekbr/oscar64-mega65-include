#include "console.h"
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x6000, , , {code, data, bss, heap, stack})
#pragma overlay(cart1, 1)
#pragma section(lowstart, 0)
#pragma region(lowram, 0x1800, 0x1840, , 1, {lowstart})

#pragma code(lowstart)
__export __noinline void low_start(void)
{
	*(volatile byte *)0x1601 = 0xa5;
}
#pragma code(code)

int main(void)
{
	io_select_mega65();
	if (!dma_memory_copy_cart(0x1800, 0x1000, 64))
		return 1;
	low_start();
	if (!dma_memory_copy_rom(0x7000, 0x2d000, 4096) || !video_charset_set(0x7000))
		return 1;
	m65_kernal_put(147);
	cartridge_text("HELLO WORLD", 7);
	m65_kernal_put(13);
	*(volatile byte *)0x1600 = 0x5a;
	for (;;) {}
	return 0;
}
