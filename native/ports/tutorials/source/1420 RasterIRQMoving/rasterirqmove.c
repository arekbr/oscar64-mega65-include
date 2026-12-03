#include "raster.h"
#include <math.h>


struct LessonRasterCode	rirq_top, rirq_bottom;

char sintab[64];

int main(void)
{
	lesson_begin();
	// Prepare sine table for movement
	for(int i=0; i<64; i++)
		sintab[i] = (int)(120 + 60 * sin(i * PI / 32)) | 1;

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

	// Start movement
	char i = 0;
	for(;;)
	{
		// Wait for the interrupts to complete
		lesson_raster_wait();

		// Wait for bottom of screen before updating
		lesson_wait_bottom();

		// Change raster lines for the two interrupts
		lesson_raster_move(0, sintab[i]);
		lesson_raster_move(1, sintab[i] + 32);

		// Sort the interrupts
		lesson_raster_sort();

		// Next position
		i = (i + 1) & 63;
	}

	return 0;
}
