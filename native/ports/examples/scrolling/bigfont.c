#include "scroll_demo.h"
#include <mega65/dma_memory.h>
#include <string.h>

byte font[2048];

// Copy the system font into local RAM for easy access
bool copyFont(void)
{
	return dma_memory_copy_rom((word)font, SCROLL_CHARSET, sizeof(font));
}

// Single row of screen has 40 characters
typedef char	ScreenRow[40];

// Screen and color space
ScreenRow * const screen = (ScreenRow *)SCROLL_SCREEN;
ScreenRow * const color = (ScreenRow *)SCROLL_COLOR;

// Start row for text
#define srow 5

// Move the screen one character to the left
void scrollLeft(void)
{
	// Loop horizontally
	for(char x=0; x<39; x++)
	{
		// Unroll vertical loop 16 times
		#pragma unroll(full)
		for(char y=0; y<16; y++)
		{
			screen[srow + y][x] = screen[srow + y][x + 1];
		}
	}
}

// Expand one column of a glyph to the right most screen column
void expand(char c, byte f)
{
	// Address of glyph data
	byte * fp = font + 8 * c;

	// Unroll eight times for each byte in glyph data
	//#pragma unroll(full)
	for(char y=0; y<8; y++)
	{
		char t = (fp[y] & f) ? 160 : 32;
		screen[srow + 2 * y + 0][39] = t;
		screen[srow + 2 * y + 1][39] = t;
	}
}

const char * text = 
	s"Lorem ipsum dolor sit amet, consetetur sadipscing elitr, sed diam nonumy eirmod tempor invidunt "
	s"ut labore et dolore magna aliquyam erat, sed diam voluptua. At vero eos et accusam et justo duo "
	s"dolores et ea rebum. Stet clita kasd gubergren, no sea takimata sanctus est Lorem ipsum dolor sit "
	s"amet. Lorem ipsum dolor sit amet, consetetur sadipscing elitr, sed diam nonumy eirmod tempor "
	s"invidunt ut labore et dolore magna aliquyam erat, sed diam voluptua. At vero eos et accusam "
	s"et justo duo dolores et ea rebum. Stet clita kasd gubergren, no sea takimata sanctus est Lorem ipsum dolor sit amet.";


int main(void)
{
	if (!scroll_demo_init(false))
		return 1;

	// Copy the font data
	if (!copyFont())
		return 1;

	// Cleat the screen
	memset(screen, 0x20, 1000);

	// Color bars
	for(int i=0; i<16; i++)
		memset(color[srow + i], i + 1, 40);

	vic4.color_back = 0;
	vic4.color_border = 0;

	// Hide left and right column
	scroll_fine_x(0);

	// Loop over text
	int	ci = 0;
	for(;;)
	{
		// Loop over glyph from left to right
		byte cf = 0x80;
		while (cf)
		{
			for(char i=0; i<2; i++)
			{
				// Pixel level scrolling
				scroll_wait_bottom();
				scroll_fine_x(4);
				scroll_wait_top();

				scroll_wait_bottom();
				scroll_fine_x(2);
				scroll_wait_top();

				scroll_wait_bottom();
				scroll_fine_x(0);
				scroll_wait_top();

				scroll_wait_bottom();
				scroll_fine_x(6);

				// Crossing character border, now scroll and show new column
				scrollLeft();
				expand(text[ci], cf);
			}

			// Next glyph column
			cf >>= 1;
		}

		// Next character
		if (!text[++ci])
			ci = 0;
	}

	return 0;
}
