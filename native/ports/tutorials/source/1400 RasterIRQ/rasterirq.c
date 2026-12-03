#include "raster.h"
#include <stdio.h>


struct LessonRasterCode	rirq_top, rirq_bottom;

int main(void)
{
	lesson_begin();
	// Init the raster IRQ system to use the kernal iterrupt vector


	// Build raster interrupt code for upper split, with two commands
	lesson_raster_build(&rirq_top, 2);
	// First command, set the border color to blue
	lesson_raster_write(&rirq_top, 0, &vic4.color_border, LESSON_BLUE);
	// Second command, set the background color to light blue
	lesson_raster_write(&rirq_top, 1, &vic4.color_back, LESSON_LT_BLUE);
	// Put the raster interrupt code at raster line 100
	lesson_raster_set(0, 100, &rirq_top);

	// Build raster interrupt code for lower split, with two commands
	lesson_raster_build(&rirq_bottom, 2);
	// First command, set the border color to light blue
	lesson_raster_write(&rirq_bottom, 0, &vic4.color_border, LESSON_LT_BLUE);
	// Second command, set the background color to blue
	lesson_raster_write(&rirq_bottom, 1, &vic4.color_back, LESSON_BLUE);
	// Put the raster interrupt code at raster line 150
	lesson_raster_set(1, 150, &rirq_bottom);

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
