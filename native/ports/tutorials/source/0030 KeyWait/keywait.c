#include "native.h"
#include <stdio.h>

volatile unsigned long counter;

int main(void)
{
	lesson_begin();
	while (!controls_key_read())
	{
		char line[32];
		sprintf(line, "PRESS KEY TO STOP %lu", counter++);
		for (byte i = 0; line[i]; ++i)
			((byte *)LESSON_SCREEN)[i] = line[i] & (line[i] >= 'A' && line[i] <= 'Z' ? 0x3f : 0x7f);
		m65_raster_wait_frame();
	}
	lesson_hold();
	return 0;
}
