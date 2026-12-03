#include "native.h"
#include <mega65/bitmap.h>
#include <oscar.h>

// Place bitmap memory underneath kernal ROM
char * const Hires	= (char *)0xe000;

// Place cell color map underneath IO
char * const Screen	= (char *)LESSON_SCREEN;
char * const Color	= (char *)LESSON_COLOR;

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

int main(void)
{
	lesson_begin();
	// Install trampoline to keep system running with ROM paged out


	// Page in RAM


	// Expand hires and first color map
	oscar_expand_lzo(Hires, ImgHires);
	oscar_expand_lzo(Screen, ImgScreen);

	// Turn IO space back on


	// Expand color attributes
	oscar_expand_lzo(Color, ImgColor);

	// Set hires multicolor mode
	video_bitmap_set((word)Screen, (word)Hires, 0, true);
	vic4.color_border = LESSON_BLACK;
	vic4.color_back = LESSON_BLACK;

	for(;;) 
		;

	lesson_hold();
	return 0;
}
