#include "native.h"

int main(void)
{
	lesson_begin();
	for(;;)
	{
		// Change border and background color
		vic4.color_border = LESSON_BLACK;
		vic4.color_back = LESSON_BLACK;

		// Wait for raster to leave screen
		while (!(vic4.ctrl1 & 0x80))
			;

		// Change border and background color
		vic4.color_border = LESSON_WHITE;
		vic4.color_back = LESSON_WHITE;

		// Wait for raster to reenter screen
		while (vic4.ctrl1 & 0x80)
			;
	}

	return 0;
}
