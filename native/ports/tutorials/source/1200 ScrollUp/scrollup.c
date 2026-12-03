#include "native.h"
#include <stdlib.h>
#include <string.h>

char * const Screen = (char *)LESSON_SCREEN;

void scroll_up(void)
{
	// Naiive implementation using library copy, takes longer than
	// a single frame
	memmove(Screen, Screen + 40, 960);
}


void fill_line(void)
{
	// Fill bottom line with new data
	for(char i=0; i<40; i++)
		Screen[40 * 24 + i] = (rand() & 1) + 77;
}

int main(void)
{
	lesson_begin();
	for(;;)
	{
		// Wait for bottom row with border color red
		vic4.color_border = LESSON_RED;
		lesson_wait_bottom();

		// Border color black during copy
		vic4.color_border = LESSON_BLACK;
		scroll_up();

		// Border color white during fill of new row
		vic4.color_border = LESSON_WHITE;
		fill_line();
	}

	return 0;
}
