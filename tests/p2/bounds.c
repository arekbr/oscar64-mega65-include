#include <mega65/io.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})

#define RESULT ((volatile byte *)0x1600)
#define TABLE ((volatile byte *)0x1700)

int main(void)
{
	struct M65TextLayout layout = { 0x5ffb0ul, 0x7fb0, 200, 40, 1, M65_TEXT_CHR16 };
	byte errors = 0;

	io_select_mega65();
	vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
	vic4_raster_ctrl_write(0x0b);
	vic4.spr_enable = 0;
	vic4.textxpos_hi = 0xa0;
	vic4.textypos_hi = 0x50;
	TABLE[16] = 0x3c;
	if (!video_text_set(&layout) || !video_text_origin_set(0x123, 0x456)
		|| !video_charset_set(0x5fffful) || !video_palette_select(3, 2, 1, 0)
		|| !video_sprite_table16_set(0x5fff0ul)
		|| !video_sprite_pointer_write(TABLE, 0, 0x5ffc0ul))
		errors |= 1;

	layout.pitch = 79;
	if (video_text_set(&layout))
		errors |= 2;
	layout.pitch = 200;
	++layout.screen_address;
	if (video_text_set(&layout))
		errors |= 4;
	--layout.screen_address;
	++layout.color_offset;
	if (video_text_set(&layout))
		errors |= 8;
	if (video_text_set(0) || video_charset_set(0x60000ul)
		|| video_text_origin_set(0x1000, 0x456))
		errors |= 16;
	if (video_palette_select(4, 2, 1, 0) || video_palette_select(3, 4, 1, 0)
		|| video_palette_select(3, 2, 4, 0) || video_palette_select(3, 2, 1, 4))
		errors |= 32;
	if (video_sprite_table16_set(0x5fff1ul) || video_sprite_table16_set(0x60000ul)
		|| video_sprite_pointer_write(TABLE, 8, 0x5ffc0ul)
		|| video_sprite_pointer_write(TABLE, 0, 0x5ffc1ul)
		|| video_sprite_pointer_write(0, 0, 0x5ffc0ul))
		errors |= 64;

	RESULT[1] = errors;
	RESULT[2] = TABLE[16];
	RESULT[0] = 0x5a;
	for (;;)
		;
}
