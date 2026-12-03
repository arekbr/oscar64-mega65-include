#include "native.h"
#include <stdio.h>

// Expand a character cell row data into text
void expand8(char c, char * s)
{
	// Loop over all eight pixel
	for(char i=0; i<8; i++)
	{
		// Check MSB and select full/empty char
		s[i] = (c & 0x80) ? '#' : '.';
		// Next bit
		c <<= 1;
	}
	// Close string
	s[8] = 0;
}

static volatile byte rom_report_done;

int main(void)
{
	static char rom_font[4096];
	io_select_mega65();
	if (!dma_memory_copy_rom((word)rom_font, LESSON_ROM_FONT, sizeof(rom_font)))
		return 1;

	// Loop over all bytes in both charsets
	for(unsigned i=0; i<4096; i++)
	{
		// String for one row of char data
		char	exs[9];

		char c = rom_font[i];

		// Expand the char row into string
		expand8(c, exs);

		// Print line
		printf("%03x : %02x - %s\n", i, c, exs);
	}

	rom_report_done = 1;
	return 0;
}
