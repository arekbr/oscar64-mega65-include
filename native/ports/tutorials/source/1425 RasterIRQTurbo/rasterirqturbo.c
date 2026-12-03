#include "native.h"
#include <stdlib.h>

static volatile byte fast_frames, slow_frames;
static bool fast;

__hwinterrupt static void clock_interrupt(void)
{
	m65_raster_irq_ack();
	if (fast)
	{
		vic4.ctrl_c &= (byte)~VIC4_CTRLC_VFAST;
		if (!(vic4.ctrl_c & VIC4_CTRLC_VFAST))
			++slow_frames;
		m65_raster_irq_compare(250);
	}
	else
	{
		vic4.ctrl_c |= VIC4_CTRLC_VFAST;
		if (vic4.ctrl_c & VIC4_CTRLC_VFAST)
			++fast_frames;
		m65_raster_irq_compare(49);
	}
	fast = !fast;
}

int main(void)
{
	lesson_begin();
	fast = true;
	m65_irq_vector_write((word)clock_interrupt);
	m65_raster_irq_arm(49);
	__asm { cli }
	// Draw the same diagonals while the raster changes the CPU clock.
	volatile byte * const screen = (volatile byte *)LESSON_SCREEN;
	for (;;)
		for (word i = 0; i < 1000; ++i)
			screen[i] = 77 + (rand() & 1);
}
