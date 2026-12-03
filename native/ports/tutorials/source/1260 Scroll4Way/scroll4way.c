#include "native.h"
#include <stdlib.h>
#include <conio.h>

char * const Screen = (char *)LESSON_SCREEN;

// Scroll one char up
void scroll_up(void)
{
	for(char i=0; i<40; i++)
	{
		#pragma unroll(full)
		for(char j=0; j<12; j++)
			Screen[40 * j + i] = Screen[40 * (j + 1) + i];
	}
	for(char i=0; i<40; i++)
	{
		#pragma unroll(full)
		for(char j=12; j<24; j++)
			Screen[40 * j + i] = Screen[40 * (j + 1) + i];
	}
}

// Scroll one char left
void scroll_left(void)
{
	for(char i=0; i<39; i++)
	{
		#pragma unroll(full)
		for(char j=0; j<12; j++)
			Screen[40 * j + i] = Screen[40 * j + i + 1];
	}
	for(char i=0; i<39; i++)
	{
		#pragma unroll(full)
		for(char j=12; j<25; j++)
			Screen[40 * j + i] = Screen[40 * j + i + 1];
	}
}

// Scroll one char right
void scroll_right(void)
{
	for(char i=39; i>0; i--)
	{
		#pragma unroll(full)
		for(char j=0; j<12; j++)
			Screen[40 * j + i] = Screen[40 * j + i - 1];
	}
	for(char i=39; i>0; i--)
	{
		#pragma unroll(full)
		for(char j=12; j<25; j++)
			Screen[40 * j + i] = Screen[40 * j + i - 1];
	}
}

// Scroll one char down
void scroll_down(void)
{
	char buffer[40];

	for(char i=0; i<40; i++)
		buffer[i] = Screen[40 * 12 + i];

	for(char i=0; i<40; i++)
	{
		#pragma unroll(full)
		for(char j=12; j>0; j--)
			Screen[40 * j + i] = Screen[40 * (j - 1) + i];
	}
	for(char i=0; i<40; i++)
	{
		#pragma unroll(full)
		for(char j=24; j>13; j--)
			Screen[40 * j + i] = Screen[40 * (j - 1) + i];
	}

	for(char i=0; i<40; i++)
		Screen[40 * 13 + i] = buffer[i];
}

// Fill line with new data
void fill_line(char y)
{
	for(char i=0; i<40; i++)
		Screen[40 * y + i] = (rand() & 1) + 77;
}

// Fill column with new data
void fill_column(char x)
{
	for(char i=0; i<25; i++)
		Screen[40 * i + x] = (rand() & 1) + 77;
}

int main(void)
{
	lesson_begin();
	// Position in pixel
	signed char ix = 0, iy = 0;

	// Velocity in pixel per frame
	signed char vx = 1, vy = 0;

	for(;;)
	{
		// Check if user pressed key
		char ch = lesson_getchx();

		// Set direction based on input
		switch (ch)
		{
		case 17:		// Down
			vx = 0; vy = 1;
			break;
		case 17 + 128:	// Up
			vx = 0; vy = -1;
			break;
		case 29:		// Right
			vx = 1; vy = 0;
			break;
		case 29 + 128:	// Left
			vx = -1; vy = 0;
			break;
		}

		// Wait for raster to reach bottom of screen
		lesson_wait_bottom();

		// Advance scroll position
		ix += vx;
		iy += vy;

		// Check if scrolled by full char
		if (ix < 0)
		{
			// Full char scroll to the left, correct offset
			ix += 8;
			// Update horizontal scroll register
			lesson_scroll_x(ix);
			// Scroll by char
			scroll_left();
			// Fill new column
			fill_column(39);			
		}
		else if (ix >= 8)
		{
			ix -= 8;
			lesson_scroll_x(ix);
			scroll_right();
			fill_column(0);
		}
		else if (iy < 0)
		{
			iy += 8;
			lesson_scroll_y(iy);
			scroll_up();
			fill_line(24);
		}
		else if (iy >= 8)
		{
			iy -= 8;
			lesson_scroll_y(iy);
			scroll_down();
			fill_line(0);
		}
		else
		{
			// Scroll by pixel offset
			lesson_scroll_y(iy);
			lesson_scroll_x(ix);
			lesson_wait_top();
		}
	}

	return 0;
}
