#include "native.h"
#include <string.h>
#include <stdlib.h>
#include <oscar.h>

// Custom screen address
char * const Screen = (char *)0xc000;

// Custom charset address
char * const Charset = (char *)LESSON_FONT;

// Color mem address
char * const Color = (char *)LESSON_COLOR;

// The charpad resource in lz compression, without the need
// for binary export
const char LaddersFont[] = {
	#embed ctm_chars lzo "../Resources/ladders.ctm"
};

const char LaddersScreen[] = {
	#embed ctm_map8 lzo "../Resources/ladders.ctm"
};

const char LaddersColor[] = {
	#embed ctm_attr1 "../Resources/ladders.ctm"
};

int main(void)
{
	lesson_begin();
	// Install memory trampoline to ensure system
	// keeps running when playing with the PLA

	// Swap in all RAM

	oscar_expand_lzo(Charset, LaddersFont);

	// Swap ROM back in

	// Expand screen map data into screen memory
	oscar_expand_lzo(Screen, LaddersScreen);

	// Color all cells according to per char color
	// Unrolling the loop to work in 6502 page size chunks
	// to avoid indirect addressing
	#pragma unroll(page)
	for(int i=0; i<1000; i++)
		Color[i] = LaddersColor[Screen[i]];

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
