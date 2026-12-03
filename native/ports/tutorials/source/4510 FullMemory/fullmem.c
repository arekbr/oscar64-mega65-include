#include <mega65/memory_map.h>
#include <c64/types.h>
#include <stdio.h>

#pragma region(main, 0x2080, M65_SYS_MAP_WINDOW, , , {code, data, bss, heap, stack})

#define LAYOUT_BASE 0x40000UL
#define LAYOUT_SIZE 50000u

int main(void)
{
	volatile byte *const window = (volatile byte *)M65_SYS_MAP_WINDOW;
	bool valid = true;
	__asm { php
		sei }

	// Read and write the same 50,000-byte contiguous physical span through MAP.
	for (byte pass = 0; pass < 2; ++pass)
	{
		for (word offset = 0; offset < LAYOUT_SIZE && valid;)
		{
			valid = m65_map_sys_window(LAYOUT_BASE + offset);
			word count = LAYOUT_SIZE - offset;
			if (count > M65_SYS_MAP_SIZE)
				count = M65_SYS_MAP_SIZE;
			for (word i = 0; i < count && valid; ++i)
			{
				byte pattern = (byte)i ^ (byte)(offset >> 13);
				if (pass)
					valid = window[i] == pattern;
				else
					window[i] = pattern;
			}
			offset += count;
		}
	}
	m65_map_sys_restore();
	__asm { plp }
	puts(valid ? "VERIFIED 50000 BYTES THROUGH MAP" : "MEMORY MAP ERROR");
	return valid ? 0 : 1;
}
