#include "raster.h"
#include <string.h>


const char * Text =
	S"LABORUM RERUM QUO. QUASI IN, SEQUI, TENETUR VOLUPTATEM RERUM "
	S"PORRO NON ET MAIORES ALIAS ODIO EST EOS. MAGNAM APERIAM CUM ET "
	S"ESSE TEMPORE ITAQUE TEMPORA VOLUPTAS ET IPSAM IPSAM EARUM. ID "
	S"SUSCIPIT QUIA RERUM REPREHENDERIT ERROR ET UT. DOLOR ID "
	S"CORPORIS, EOS? UNDE VERO ISTE QUIA? EAQUE EAQUE. IN. AUT ID "
	S"EXPEDITA ILLUM MOLESTIAS, ";

// Raster interrupt command structure for change to scrolled and back

struct LessonRasterCode	scroll, bottom;

int main(void)
{
	lesson_begin();
	m65_scroll_window(96, 98, 498);
	// Init the raster IRQ system to use the kernal iterrupt vector


	// Build switch to scroll line IRQ
	lesson_raster_build(&scroll, 1);
	// Change control register two with this IRQ
	lesson_raster_write(&scroll, 0, &vic4.textxpos_lo, 80);
	// Put it onto the scroll line
	lesson_raster_set(0, 50 + 24 * 8, &scroll);

	// Build the switch to normal IRQ
	lesson_raster_build(&bottom, 1);
	// re-enable left and right column and reset horizontal scroll
	lesson_raster_write(&bottom, 0, &vic4.textxpos_lo, 80);
	// place this at the bottom
	lesson_raster_set(1, 250, &bottom);

	// sort the raster IRQs
	lesson_raster_sort();

	// start raster IRQ processing
	lesson_raster_start();

	// Loop through text
	int	x = 0;
	for(;;)
	{
		// wait for raster reaching bottom of screen
		lesson_raster_wait();
		// Update raster IRQ for scroll line with new horizontal scroll offset		
		lesson_raster_data(&scroll, 0, 80 + 2 * (7 - (x & 7)));
		// Copy scrolled version of text when switching over char border
		if ((x & 7) == 0)
			memcpy((char *)LESSON_SCREEN + 40 * 24, Text + ((x >> 3) & 255), 40);
		x++;
	}

	return 0;
}
