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
const char MilitaryFont[] = {
	#embed ctm_chars lzo "../Resources/militaryfont.ctm"
};

int main(void)
{
	lesson_begin();
	// Install memory trampoline to ensure system
	// keeps running when playing with the PLA

	// Swap in all RAM

	oscar_expand_lzo(Charset, MilitaryFont);

	// Swap ROM back in

	// Fill screen with all chars
	for(unsigned i=0; i<1000; i++)	
		Screen[i] = i & 63;
	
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
