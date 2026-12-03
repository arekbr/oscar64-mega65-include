#include "bitmap_demo.h"
#include <gfx/bitmap.h>
#include <math.h>
#include <string.h>
#include <conio.h>

char *	const	Color = (char *)0x8400;
char *	const	Hires =	(char *)0xa000;

Bitmap		Screen;
ClipRect	Clip = {0, 0, 320, 200};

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

void draw(float x, float y, float a, float s)
{
	if (s < 6.0)
		return;

	float	tx = x + cos(a) * s;
	float	ty = y + sin(a) * s;

	bm_line(&Screen, &Clip, x, y, tx, ty, 0xff, LINOP_SET);

	draw(tx, ty, a + 0.3, s * 0.9);
	draw(tx, ty, a - 0.4, s * 0.8);
}

int main(void)
{
	init();

	draw(140, 199, PI * 1.5, 32);

	done();
	
	return 0;
}
