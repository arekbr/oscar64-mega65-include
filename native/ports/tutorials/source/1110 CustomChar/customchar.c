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
	// Copy the char data into charset mem
	memcpy(Charset, Smiley, sizeof(Smiley));

	// Fill screen with random 0 and 1 chars
	for(unsigned i=0; i<1000; i++)	
		Screen[i] = rand() & 1;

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
