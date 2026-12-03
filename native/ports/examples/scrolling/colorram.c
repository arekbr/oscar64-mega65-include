#include "scroll_demo.h"
#include <string.h>
#include <stdlib.h>

// Screen and color space
#define screen ((byte *)SCROLL_SCREEN)
#define color ((byte *)SCROLL_COLOR)

// Macro for easy access to screen and color space
#define sline(x, y) (screen + 40 * (y) + (x))
#define cline(x, y) (color + 40 * (y) + (x))

// Column buffer for one prepared column of screen and color data
char rbuff[25], cbuff[25];

// Split into three scrolling sections to race the beam
#define SPLIT1	8
#define SPLIT2	16

// Scroll top section
void scrollLeft0(void)
{
	for(char x=0; x<39; x++)
	{
		#pragma unroll(full)
		for(char y=0; y<SPLIT1; y++)
		{
			sline(0, y)[x] = sline(1, y)[x];
			cline(0, y)[x] = cline(1, y)[x];
		}
	}

	#pragma unroll(full)
	for(char y=0; y<SPLIT1; y++)
	{
		sline(0, y)[39] = rbuff[y];
		cline(0, y)[39] = cbuff[y];
	}
}

// Scroll bottom two sections
void scrollLeft1(void)
{
	for(char x=0; x<39; x++)
	{
		#pragma unroll(full)
		for(char y=SPLIT1; y<SPLIT2; y++)
		{
			sline(0, y)[x] = sline(1, y)[x];
			cline(0, y)[x] = cline(1, y)[x];
		}
	}
	#pragma unroll(full)
	for(char y=SPLIT1; y<SPLIT2; y++)
	{
		sline(0, y)[39] = rbuff[y];
		cline(0, y)[39] = cbuff[y];
	}

	for(char x=0; x<39; x++)
	{
		#pragma unroll(full)
		for(char y=SPLIT2; y<25; y++)
		{
			sline(0, y)[x] = sline(1, y)[x];
			cline(0, y)[x] = cline(1, y)[x];
		}
	}
	#pragma unroll(full)
	for(char y=SPLIT2; y<25; y++)
	{
		sline(0, y)[39] = rbuff[y];
		cline(0, y)[39] = cbuff[y];
	}
}


// Prepare a new column with random data
void prepcol(void)
{
	for(char i=0; i<25; i++)
	{
		unsigned r = rand();
		cbuff[i] = r & 15;
		rbuff[i] = (r & 16) ? 102 : 160;
	}
}

int main(void)
{
	if (!scroll_demo_init(false))
		return 1;

	// Clear the screen
	memset(screen, 0x20, 1000);
	memset(color, 7, 1000);

	vic4.color_back = 0;
	vic4.color_border = 0;

	char	x = 0;

	for(;;)
	{
		// Advance one pixel

		x = (x + 1) & 7;

		// If we will cross the character boundary, scroll the top section
		if (x == 0)
		{
			// Wait for raster reaching bottom of first section
			scroll_wait_line(50 + 8 * SPLIT1);
			// Scroll first section
			scrollLeft0();
		}

		// Wait for bottom of screen
		scroll_wait_bottom();

		// Update the pixel offset
		scroll_fine_x((7 - x) & 7);

		if (x == 0)
		{
			// Scroll the bottom section if needed
			scrollLeft1();
		}
		else 
		{
			// Update the new column somewhere in the middle of the character
			if (x == 4)
				prepcol();
			scroll_wait_top();
		}
	}

	return 0;

}
