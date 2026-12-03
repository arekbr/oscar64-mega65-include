#include "raster.h"
#include <mega65/bitmap.h>
#include <string.h>
#include <oscar.h>

// Place bitmap memory underneath kernal ROM
char * const Hires	= (char *)0xe000;

// Place cell color map in normal RAM
char * const Screen	= (char *)0xc000;
char * const Color	= (char *)LESSON_COLOR;

// Copy of font from ROM to RAM
char * const Font	= (char *)LESSON_FONT;

// Compressed bitmap image and color data
static const char ImgHires[] = {
	#embed 8000 0 lzo "../Resources/blumba.mcimg"
};

static const char ImgScreen[] = {
	#embed 1000 8000 lzo "../Resources/blumba.mcimg"
};

static const char ImgColor[] = {
	#embed 1000 9000 lzo "../Resources/blumba.mcimg"
};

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
	// Install trampoline to keep system running with ROM paged out


	// Page in RAM


	// Expand hires and first color map
	oscar_expand_lzo(Hires, ImgHires);
	oscar_expand_lzo(Screen, ImgScreen);

	// Copy system font into RAM
	dma_memory_copy_rom((word)Font, LESSON_ROM_FONT, 2048);

	// Turn IO space back on


	// Expand color attributes
	oscar_expand_lzo(Color, ImgColor);

	// Set hires multicolor mode
	video_bitmap_set((word)Screen, (word)Hires, 0, true);
	vic4.color_border = LESSON_BLACK;
	vic4.color_back = LESSON_BLACK;

	// Init the raster IRQ system to use the kernal iterrupt vector


	// Build switch to scroll line IRQ
	lesson_raster_build(&scroll, 5);
	// Wait until end of line

	// Switch to text mode
	lesson_raster_write(&scroll, 1, &vic4.ctrl1, 0x1b);
	// Change control register two with this IRQ
	lesson_raster_write(&scroll, 2, &vic4.textxpos_lo, 80);
	lesson_raster_write(&scroll, 0, &vic4.ctrl2, 8);
	// Memory map for font
	lesson_raster_write(&scroll, 3, &vic4.charptr_hi, LESSON_FONT >> 8);
	lesson_raster_write(&scroll, 4, &vic4.charptr_lo, (byte)LESSON_FONT);
	// Put it onto the scroll line
	lesson_raster_set(0, 48 + 24 * 8, &scroll);

	// Build the switch to normal IRQ
	lesson_raster_build(&bottom, 5);
	// restore hires mode
	lesson_raster_write(&bottom, 0, &vic4.ctrl1, 0x3b);
	// re-enable left and right column and reset horizontal scroll
	lesson_raster_write(&bottom, 1, &vic4.ctrl2, 0x18);
	// restore memory address
	lesson_raster_write(&bottom, 2, &vic4.charptr_hi, 0xe0);
	lesson_raster_write(&bottom, 3, &vic4.charptr_lo, 0);
	lesson_raster_write(&bottom, 4, &vic4.textxpos_lo, 80);
	// place this at the bottom
	lesson_raster_set(1, 250, &bottom);

	// sort the raster IRQs
	lesson_raster_sort();

	// start raster IRQ processing
	lesson_raster_start();

	// Add some color flow for the scroll area
	Color[40 * 24 +  0] = LESSON_DARK_GREY;
	Color[40 * 24 +  1] = LESSON_MED_GREY;
	Color[40 * 24 +  2] = LESSON_LT_GREY;
	memset(Color + 40 * 24 + 3, LESSON_WHITE, 33);
	Color[40 * 24 + 36] = LESSON_LT_GREY;
	Color[40 * 24 + 37] = LESSON_MED_GREY;
	Color[40 * 24 + 38] = LESSON_DARK_GREY;

	// Loop through text
	int	x = 0;
	for(;;)
	{
		// wait for raster reaching bottom of screen
		lesson_raster_wait();
		// Update raster IRQ for scroll line with new horizontal scroll offset		
		lesson_raster_data(&scroll, 2, 80 + 2 * (7 - (x & 7)));
		// Copy scrolled version of text when switching over char border
		if ((x & 7) == 0)
			memcpy((char *)Screen + 40 * 24, Text + ((x >> 3) & 255), 40);
		x++;
	}

	return 0;
}
