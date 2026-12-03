#include "bitmap_demo.h"
#include <gfx/mcbitmap.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <math.h>

#define Color1	((char *)0x8400)
#define Color2	((char *)0xd800)
#define Hires	((char *)0xa000)

Bitmap		sbm;

int main(void)
{
	demo_begin();

	video_bitmap_set((word)Color1, (word)Hires, 0, true);

	vic4.color_back = VCOL_BLACK;
	vic4.color_border = VCOL_BLACK;

	memset(Color1, 0x67, 1000);
	memset(Color2, 0x02, 1000);
	memset(Hires, 0, 8000);

	bm_init(&sbm, Hires, 40, 25);

	ClipRect	scr = { 0, 0, 320, 200 };

	byte phase = 0;
	for(;;)
	{
		for(int i=0; i<20; i++)
		{
			bmmc_circle_fill(&sbm, &scr, rand() % 320, rand() % 200, 5 + rand() % 40, MixedColors[1][1]);
		}
		for(int i=0; i<20; i++)
		{
			bmmc_circle_fill(&sbm, &scr, rand() % 320, rand() % 200, 5 + rand() % 40, MixedColors[0][0]);
		}
		if (phase == 0) demo_checkpoint(0x31);
		bmmc_flood_fill(&sbm, &scr, 210, 100, 2);
		if (phase == 0) demo_checkpoint(0x32);
		bmmc_flood_fill(&sbm, &scr, 60, 140, 3);
		if (phase == 0) demo_checkpoint(0x33);
		phase = 1;
	}

}
