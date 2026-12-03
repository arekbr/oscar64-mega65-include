#include "raster.h"
#include <stdio.h>


struct LessonRasterCode	rirq_bar[16];

int main(void)
{
	lesson_begin();
	// Init the raster IRQ system to use the kernal iterrupt vector


	for(char i=0; i<16; i++)
	{
		// Build raster interrupt code for upper split, with two commands
		lesson_raster_build(rirq_bar + i, 2);
		// First command, set the border color to blue
		lesson_raster_write(rirq_bar + i, 0, &vic4.color_border, i);
		// Second command, set the background color to light blue
		lesson_raster_write(rirq_bar + i, 1, &vic4.color_back, i);

		// Put the raster interrupt code at raster line 100
		lesson_raster_set(i, 111 + 8 * i, rirq_bar + i);
	}

	// Prepare the raster IRQ order
	lesson_raster_sort();

	// start raster IRQ processing
	lesson_raster_start();

	// Do something to show that the raster bars continue without
	// main thread pumping
	for(;;)
	{
		static const char message[] = S"HELLO WORLD ";
		for (word i = 0; i < 1000; ++i)
			((volatile char *)LESSON_SCREEN)[i] = message[i % (sizeof(message) - 1)];
	}

	return 0;
}
