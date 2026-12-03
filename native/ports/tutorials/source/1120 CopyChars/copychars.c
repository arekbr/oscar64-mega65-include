#include "native.h"
#include <string.h>
#include <stdlib.h>

// Custom screen address
char * const Screen = (char *)0xc000;

// Custom charset address
char * const Charset = (char *)LESSON_FONT;

// Color mem address
char * const Color = (char *)LESSON_COLOR;

// Two custom characters
const char Smiley[] = {
	0b01111100,
	0b11111110,
	0b10010010,
	0b11111110,
	0b10000010,
	0b11000110,
	0b01111100,
	0b00000000,

	0b01111100,
	0b11111110,
	0b10010010,
	0b11111110,
	0b11000110,
	0b10111010,
	0b01111100,
	0b00000000,
	
};

int main(void)
{
	lesson_begin();
	// Install memory trampoline to ensure system
	// keeps running when playing with the PLA

	// Swap in char ROM
	// Copy system charset into RAM underneath char ROM
	dma_memory_copy_rom((word)Charset, LESSON_ROM_FONT, 2048);	
	// Copy custom chars
	memcpy(Charset + 128 * 8, Smiley, sizeof(Smiley));
	// Swap out char ROM

	// Fill screen with all chars
	for(unsigned i=0; i<1000; i++)	
		Screen[i] = i;
	
	// Color all cells yellow
	memset(Color, LESSON_YELLOW, 1000);

	// Background and border black
	vic4.color_border = LESSON_BLACK;
	vic4.color_back = LESSON_BLACK;

	// Set VIC to show custom screen with custom charset
	lesson_text((word)Screen, (word)Charset, false);

	// Loop forever
	while (true)
		;

	lesson_hold();
	return 0;
}
