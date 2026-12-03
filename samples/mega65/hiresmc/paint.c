// Native input port of Oscar64 samples/hiresmc/paint.c (156307c).
#include "bitmap_demo.h"
#include <mega65/raster.h>
#include <gfx/mcbitmap.h>
#include <string.h>

#define INK_ATTRIBUTES ((char *)0x8400)
#define PIXELS ((char *)0xa000)
#define COLORS ((char *)0xd800)
#define POINTERS ((volatile byte *)0x8800)
#define CURSOR ((volatile byte *)0x8840)

static Bitmap paint;
static ClipRect bounds = {0, 0, 320, 200};
static word x = 160;
static word y = 100;
static byte color = 1;
static const char *const brushes[10] = {
	MixedColors[0][0], MixedColors[1][1], MixedColors[2][2], MixedColors[3][3],
	MixedColors[1][0], MixedColors[1][2], MixedColors[1][3], MixedColors[2][0],
	MixedColors[2][3], MixedColors[3][0]
};
static const byte fill_colors[10] = {0, 1, 2, 3, 1, 1, 1, 2, 2, 3};

static void position_cursor(void)
{
	word cursor_x = x + 17;
	vic4.spr_pos[0].x = (byte)cursor_x;
	vic4.spr_pos[0].y = (byte)(y + 43);
	vic4.spr_msbx = (byte)(cursor_x >> 8);
}

static void start(void)
{
	demo_begin();
	memset(INK_ATTRIBUTES, 0x67, 1000);
	memset(COLORS, 0x02, 1000);
	memset(PIXELS, 0, 8000);
	bm_init(&paint, PIXELS, 40, 25);
	video_bitmap_set((word)INK_ATTRIBUTES, (word)PIXELS, 0, true);
	vic4.color_back = 0;
	vic4.color_border = 0;

	for (byte i = 0; i < 64; ++i)
		CURSOR[i] = 0;
	for (byte i = 0; i < 15; ++i)
		CURSOR[3 * i] = 1;
	CURSOR[21] = 0xff;
	CURSOR[22] = 0xfe;
	video_sprite_pointer_write(POINTERS, 0, (word)CURSOR);
	video_sprite_table16_set((word)POINTERS);
	vic4.spr_xsmsbs = 0;
	vic4.spr_ymsbs = 0;
	vic4.spr_ysmsbs = 0;
	vic4.spr_expand_x = 0;
	vic4.spr_expand_y = 0;
	vic4.spr_priority = 0;
	vic4.spr_multi = 0;
	vic4.spr_x64_en = 0;
	vic4.spr_hgt_en = 0;
	vic4.spr16_en = 0;
	vic4.spr_v400_en = 0;
	vic4.spr_alpha_en = 0;
	vic4.spr_yadj = vic4.rasline0 & VIC4_RASLINE0_NTSC ? 24 : 0;
	vic4.spr_color[0] = 1;
	position_cursor();
	vic4.spr_enable = 1;

	cia1.ddra = 0;
	cia1.ddrb = 0;
	demo_mark(0x31);
}

int main(void)
{
	start();
	for (;;)
	{
		byte key = controls_key_read();
		byte stick = controls_joystick2();
		byte letter = key & 0xdf;
		if ((letter == 'A' || (stick & CIA_JOY_LEFT)) && x)
			--x;
		if ((letter == 'D' || (stick & CIA_JOY_RIGHT)) && x < 319)
			++x;
		if ((letter == 'W' || (stick & CIA_JOY_UP)) && y)
			--y;
		if ((letter == 'S' || (stick & CIA_JOY_DOWN)) && y < 199)
			++y;
		if (key >= '0' && key <= '9')
			color = key - '0';
		position_cursor();

		if (key == ' ' || (stick & CIA_JOY_FIRE))
		{
			bmmc_circle_fill(&paint, &bounds, x, y, 5, brushes[color]);
			demo_mark(0x32);
		}
		if (letter == 'E')
			bmmc_circle_fill(&paint, &bounds, x, y, 5, MixedColors[0][0]);
		if (letter == 'F')
			bmmc_flood_fill(&paint, &bounds, x, y, fill_colors[color]);
		if (key == 13)
			bmmcu_rect_fill(&paint, 0, 0, 320, 200, 0);
		m65_raster_wait_frame();
	}
	return 0;
}
