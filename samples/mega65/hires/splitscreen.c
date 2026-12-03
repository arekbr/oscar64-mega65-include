// Native VIC-IV port of Oscar64 samples/hires/splitscreen.c (156307c).
#include "bitmap_demo.h"
#include <mega65/raster_schedule.h>
#include <mega65/standalone.h>
#include <c64/charwin.h>
#include <gfx/bitmap.h>
#include <stdio.h>
#include <string.h>

#define ATTRIBUTES ((char *)0x8400)
#define PIXELS ((char *)0xa000)

static const struct M65RasterWrite bitmap_mode[] = {
	{ &vic4.charptr_hi, 0xa0 }, { &vic4.ctrl1, 0x3b }
};
static const struct M65RasterWrite text_mode[] = {
	{ &vic4.charptr_hi, 0x10 }, { &vic4.ctrl1, 0x1b }
};
static const struct M65RasterEvent split[] = {
	{ 20, bitmap_mode, 2 }, { 211, text_mode, 2 }
};

static Bitmap screen;
static ClipRect bounds = {0, 0, 320, 158};
static CharWin status, input;
static const char white[] = {255,255,255,255,255,255,255,255};
static const char black[] = {0,0,0,0,0,0,0,0};
static const char checkered[] = {85,170,85,170,85,170,85,170};

static void edit_line(char line[40])
{
	byte length = 0;
	byte key;
	while ((key = demo_key()) != 13)
	{
		if ((key == ' ' || (key >= '0' && key <= '9')) && length < 39)
		{
			line[length] = key;
			cwin_putat_char(&input, length++, 0, key, 1);
		}
		else if ((key == 8 || key == 20) && length)
			cwin_putat_char(&input, --length, 0, ' ', 1);
	}
	line[length] = 0;
}

int main(void)
{
	m65_take_machine();
	demo_begin();
	memset(ATTRIBUTES, 0x10, 1000);
	memset(PIXELS, 0, 8000);
	vic4.color_back = 0;
	video_bitmap_set((word)ATTRIBUTES, (word)PIXELS, 0, false);
	bm_init(&screen, PIXELS, 40, 25);
	bmu_rect_pattern(&screen, 0, 0, 320, 160, checkered);
	bmu_rect_fill(&screen, 0, 159, 320, 1);
	bmu_rect_clear(&screen, 0, 158, 320, 1);
	cwin_init(&status, ATTRIBUTES, 0, 20, 40, 4);
	cwin_init(&input, ATTRIBUTES, 0, 24, 40, 1);
	cwin_clear(&status);
	cwin_putat_string(&status, 0, 0, p"Enter x, y and radius for circle", 7);
	if (!m65_raster_schedule_start(split, 2))
		return 1;
	__asm { cli }
	demo_mark(0x31);

	for (;;)
	{
		char line[40];
		int x, y, radius;
		cwin_clear(&input);
		edit_line(line);
		int count = sscanf(line, "%d %d %d", &x, &y, &radius);
		cwin_putat_string(&status, 0, 1, line, 14);
		if (count == 3 && x >= 0 && x < 320 && y >= 0 && y < 158
			&& radius > 0 && radius < 126)
		{
			sprintf(line, p"N: %d X: %3d Y: %3d R: %2d", count, x, y, radius);
			cwin_putat_string(&status, 0, 2, line, 7);
			bm_circle_fill(&screen, &bounds, x, y, radius + 1, black);
			bm_circle_fill(&screen, &bounds, x, y, radius - 1, white);
			demo_mark(0x32);
		}
	}
	return 0;
}
