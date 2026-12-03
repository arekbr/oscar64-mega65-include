#include "native.h"

// Pointer to first byte of screen memory
byte * const Screen = (byte*)LESSON_SCREEN;

int main(void)
{
	lesson_begin();
	// Fill screen memory with all 256 characters
	for(int i=0; i<256; i++)
		Screen[i] = i;

	lesson_hold();
	return 0;
}
