#include "native.h"
#include <mega65/bitmap.h>
#include <string.h>

// Make room for second hires color buffer at $C400–$C7FF in bank zero


// The two bitmap buffers
static char * const Hires1 = (char *)0xe000;
static char * const Hires2 = (char *)0xa000;

// The two color buffers
static char * const Color1 = (char *)0xc000;
static char * const Color2 = (char *)0xc400;

// Color RAM
static char * const ColorR = (char *)LESSON_COLOR;

// Source image hires part
const char SrcHires[] = {
	#embed 19200 0 "../Resources/mchiresscroll.bin"	
};

// Source image first color part
const char SrcColor0[] = {
	#embed 2400 19200 "../Resources/mchiresscroll.bin"
};

// Source image second color part
const char SrcColor1[] = {
	#embed 2400 21600 "../Resources/mchiresscroll.bin"
};

// Scroll up one char row
void scroll(unsigned n, char * hp, char * cp)
{
	// Source data pointers
	const char * hdata = SrcHires + 8 * n;
	const char * cdata = SrcColor0 + n;
	const char * rdata = SrcColor1 + n;

	// Hires pointers to copy in chunks of 1600 bytes
	char * dp = hp;
	const char * sp = hdata;

	// Copy five chunks, one for each raster line, takes more
	// than one frame, so we get a one line every to frames
	// scroll speed
	for(int j=0; j<5; j++)
	{
		// copy chunk of hires data
		memcpy(dp, sp, 1600);
		dp += 1600;
		sp += 1600;

		// sync with the raster
		lesson_wait_bottom();
		// scroll one line
		lesson_scroll_y((6 - j));
	}

	// copy color 0 data, takes ~1 frame
	memcpy(cp, cdata, 1000);
	lesson_wait_bottom();
	lesson_wait_top();

	// sync with raster, and scroll to next line
	lesson_wait_bottom();
	lesson_scroll_y(1);

	// final raster scroll with no work to do
	lesson_wait_top();
	lesson_wait_bottom();
	lesson_wait_top();
	lesson_wait_bottom();
	lesson_scroll_y(0);

	// and now the tricky part, copying the color buffer
	lesson_wait_top();
	lesson_wait_bottom();

	// wait for top of screen, so we have max time to copy
	lesson_wait_line(50);

	// copy color buffer
	memcpy(ColorR, rdata, 1000);

	// and toggle double buffer
	video_bitmap_set((word)cp, (word)hp, 0, true);
	lesson_scroll_y(7);
}

int main(void)
{
	lesson_begin();
	// border and background
	vic4.color_back = LESSON_BLACK;
	vic4.color_border = LESSON_BLACK;

	// start with a blank screen
	memset(Hires2, 0, 8000);
	memset(Color2, 0, 1000);
	memset(ColorR, 0, 1000);
	video_bitmap_set((word)Color2, (word)Hires2, 0, true);

	__asm { sei }

	// loop through image in 40 (320) byte chunks
	unsigned	n = 0;	
	for(int i=0; i<280; i+=16)
	{
		// First frame
		scroll(n, Hires1, Color1);
		n += 40;

		// Second frame
		scroll(n, Hires2, Color2);
		n += 40;
	}


	lesson_hold();
	return 0;
}
