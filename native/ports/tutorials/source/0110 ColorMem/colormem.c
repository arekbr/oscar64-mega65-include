#include "native.h"

// Pointer to first byte of screen memory
byte * const Screen = (byte*)LESSON_SCREEN;

// Pointer of first byte of color memory
byte * const Color = (byte*)LESSON_COLOR;

int main(void)
{
	lesson_begin();
	// Iterate over all 25 lines
	for(char y=0; y<25; y++)
	{
		// Iterate over all columns
		for(char x=0; x<40; x++)
		{
			// Put a negative space (full character cell)
			Screen[40 * y + x] = 160;

			// Vertical colour bars
			Color[40 * y + x] = 2 * x / 5;
		}
	}

	lesson_hold();
	return 0;
}
