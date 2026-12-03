#include "bitmap_demo.h"
#include <gfx/bitmap.h>
#include <string.h>
#include <conio.h>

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

void draw(ClipRect * cr, byte pattern)
{
	for(int i=0; i<40; i ++)
	{
		bm_line(&Screen, cr, 8 * i, 0, 319, 5 * i, pattern, LINOP_SET);
		bm_line(&Screen, cr, 319, 5 * i, 319 - 8 * i, 199, pattern, LINOP_SET);
		bm_line(&Screen, cr, 319 - 8 * i, 199, 0, 199 - 5 * i, pattern, LINOP_SET);
		bm_line(&Screen, cr, 0, 199 - 5 * i, 8 * i, 0, pattern, LINOP_SET);
	}
}

int main(void)
{
	init();

	ClipRect	cr = {0, 0, 320, 200};

	draw(&cr, 0xff);
	draw(&cr, 0x00);

	draw(&cr, 0xff);
	draw(&cr, 0xaa);
	draw(&cr, 0x88);
	draw(&cr, 0x80);
	demo_mark(0x5a);
	demo_key();
	draw(&cr, 0x00);
	demo_mark(0x6a);
	for (;;) {}

	done();
	
	return 0;
}
