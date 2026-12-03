#include "bitmap_demo.h"
#include <gfx/bitmap.h>
#include <string.h>
#include <conio.h>
#include <stdlib.h>
#include <stdio.h>

#define Color	((char *)0x8400)
#define Hires	((char *)0xa000)

Bitmap		Screen;

void init(void)
{
	demo_begin();

	memset(Color, 0x01, 1000);
	memset(Hires, 0x00, 8000);

	video_bitmap_set((word)Color, (word)Hires, 0, false);

	vic4.color_border = VCOL_WHITE;

	bm_init(&Screen, Hires, 40, 25);	
}

void done(void)
{

	demo_end();
}

char field[160];
static word frames;
static byte raster_high;

void fill(void)
{
	for(int i=0; i<160; i++)
		field[i] = i;
}

void shuffle(void)
{
	for(int i=0; i<160; i++)
	{
		int j = rand() % 160;
		char t = field[i];
		field[i] = field[j];
		field[j] = t;
	}	
}

void draw(unsigned i)
{
	byte high = vic4_raster_ctrl_read() & 0x80;
	if (!high && raster_high)
		++frames;
	raster_high = high;
	bmu_line(&Screen, 2 * i, 0, 2 * i, field[i], 0x00, LINOP_SET);
	bmu_line(&Screen, 2 * i, field[i], 2 * i, 160, 0xff, LINOP_SET);
}

void partition(int l, int r)
{
	while (l < r)
	{
		int i = l;
		int j = r;		
		char pi = field[(r + l) >> 1];
		while (i <= j)
		{
			while (field[i] > pi)
				i++;
			while (field[j] < pi)
				j--;
			if (i <= j)
			{
				char t = field[i];
				field[i] = field[j];
				field[j] = t;
				draw(i);
				draw(j);
				i++;
				j--;
			}
		}

		partition(l, j);
		l = i;
	}
}

int main(void)
{
	init();

	fill();
	shuffle();

	for(int i=0; i<160; i++)
		draw(i);

	frames = 0;
	demo_checkpoint(0x31);
	partition(0, 159);

	char	t[20];
	sprintf(t, "TIME : %.1f SECS.", (float)frames / ((vic4.rasline0 & VIC4_RASLINE0_NTSC) ? 60 : 50));
	bmu_put_chars(&Screen, 4, 170, t, strlen(t), BLTOP_COPY);

	done();
	
	return 0;
}
