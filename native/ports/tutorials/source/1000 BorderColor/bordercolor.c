#include "native.h"

int main(void)
{
	lesson_begin();
	for (byte color = 0; ; color = (color + 1) & 15)
	{
		vic4.color_border = color;
		m65_raster_wait_frame();
	}
	return 0;
}
