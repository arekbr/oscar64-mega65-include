#include <string.h>
#include "bitmap_demo.h"
#include <conio.h>

// Address of hires buffer and color buffer
#define Screen	((char *)0xa000)
#define Color	((char *)0x8400)

int main(void)
{

	demo_begin();

	// Switch VIC into hires mode
	video_bitmap_set((word)Color, (word)Screen, 0, false);

	// Clear the screen
	memset(Screen, 0, 8000);
	memset(Color, 0x10, 1000);

	// Loop over all pixels
	int	py, px;
	
	for(py=0; py<200; py++)
	{
		for(px=0; px<320; px++)
		{
			// Value in the complex plane

			float	xz = (float)px * (3.5 / 320.0)- 2.5;
			float	yz = (float)py * (2.0 / 200.0) - 1.0;
			
			// Iterate up to 32 times
			float	x = 0.0, y = 0.0;
			int		i;
			for(i=0; i<32; i++)
			{
				if (x * x + y * y > 4.0) break;
						
				float	xt = x * x - y * y + xz;
				y = 2 * x * y + yz;
				x = xt;
			}
		
			// Set a pixel if exceeds bound in less than 32 iterations
			if (i < 32)
				Screen[320 * (py >> 3) + (py & 7) + (px & ~7)] |= 0x80 >> (px & 7);
		}
	}

	demo_end();

	return 0;
}
