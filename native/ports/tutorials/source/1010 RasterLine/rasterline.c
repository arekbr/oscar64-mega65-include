#include "native.h"

int main(void)
{
	lesson_begin();
	for(;;)
	{
		vic4.color_border = vic4.raster >> 4;
	}

	return 0;
}
