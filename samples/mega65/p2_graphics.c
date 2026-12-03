#include <mega65/input.h>
#include <mega65/io.h>
#include <mega65/video.h>

// Keep code, data and C stack below the screen and graphics buffers.
#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})

#define SCREEN40 0x4000
#define SCREEN80 0x5000
#define COLOR40 0x0018
#define COLOR80 0x0402
#define DECOY_COLOR 0x0108
#define CHARSET 0x6000
#define FCM_ID 0x1c0
#define NCM_ID 0x1c1
#define SPRITE 0x7800
#define BLANK_SPRITE 0x7840
#define SPRITE_TABLE 0x7e00
#define DECOY_TABLE 0x7e10

#define RAM(address) ((volatile byte *)(address))
#define COLOR(address) RAM(0xd800 + (address))

static const struct M65TextLayout text40 = { SCREEN40, COLOR40, 44, 40, 4, 0 };
static const struct M65TextLayout text80 = { SCREEN80, COLOR80, 164, 80, 4, M65_TEXT_CHR16 };

enum DemoMode
{
	DEMO_TEXT40,
	DEMO_TEXT80,
	DEMO_EXTENDED,
	DEMO_SHIFT,
	PROBE_WRONG_PITCH,
	PROBE_WRONG_PALETTE,
	PROBE_WRONG_SPRITE_TABLE,
	PROBE_NO_GOTOX,
	PROBE_NO_FCM,
	PROBE_NO_NCM,
	PROBE_WRONG_COLPTR,
};

static void draw_edges(const struct M65TextLayout *layout)
{
	volatile byte *screen = RAM((word)layout->screen_address);
	volatile byte *color = COLOR(layout->color_offset);
	byte cell_bytes = (layout->flags & M65_TEXT_CHR16) ? 2 : 1;
	word right = (layout->columns - 1) * cell_bytes;

	for (byte row = 0; row < layout->rows; ++row)
	{
		for (word index = 0; index < layout->pitch; ++index)
		{
			screen[index] = 0;
			color[index] = 0;
		}
		screen[0] = 1;
		screen[right] = 2;
		color[cell_bytes - 1] = row + 1;
		color[right + cell_bytes - 1] = 4 - row;
		if (cell_bytes == 2)
		{
			screen[1] = 1;
			screen[right + 1] = 1;
		}
		screen += layout->pitch;
		color += layout->pitch;
	}
}

static void prepare_data(void)
{
	vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
	draw_edges(&text40);
	draw_edges(&text80);
#ifdef P2_PROBE_MODE
	for (word index = 0; index < text80.pitch * text80.rows; ++index)
		COLOR(DECOY_COLOR)[index] = 0;
#endif
	vic4.ctrl_a &= ~VIC3_CTRLA_CRAM2K;

	for (byte row = 0; row < 8; ++row)
	{
		RAM(CHARSET)[row] = 0;
		RAM(CHARSET + 8)[row] = 0xf0;
		RAM(CHARSET + 16)[row] = 0x0f;
		RAM(CHARSET + 0x101 * 8)[row] = 0xaa;
		RAM(CHARSET + 0x102 * 8)[row] = 0x55;
		RAM(CHARSET + 64 * 8)[row] = 0;
		RAM(CHARSET + FCM_ID * 8)[row] = 0;
		RAM(CHARSET + NCM_ID * 8)[row] = 0;
	}
	for (byte offset = 0; offset < 64; offset += 8)
	{
		for (byte column = 0; column < 4; ++column)
		{
			RAM(FCM_ID * 64)[offset + column] = 0x31;
			RAM(FCM_ID * 64)[offset + column + 4] = 0x32;
		}
	}
	for (byte index = 0; index < 64; ++index)
	{
		RAM(NCM_ID * 64)[index] = 0x21;
		RAM(SPRITE)[index] = 0;
		RAM(BLANK_SPRITE)[index] = 0;
	}
	for (byte row = 0; row < 21; ++row)
	{
		RAM(SPRITE)[row * 3] = 0xff;
		RAM(SPRITE)[row * 3 + 1] = row == 10 ? 0xff : 0;
		RAM(SPRITE)[row * 3 + 2] = 0xff;
	}
	video_sprite_pointer_write(RAM(SPRITE_TABLE), 0, SPRITE);
	video_sprite_pointer_write(RAM(DECOY_TABLE), 0, BLANK_SPRITE);
}

static void prepare_palette(void)
{
	vic4.ctrl_a |= VIC3_CTRLA_PAL;
	video_palette_select(1, 2, 3, 0);
	video_palette_rgb(0, 0, 0, 0);
	for (byte index = 1; index <= 4; ++index)
		video_palette_rgb(index, 0x7e, 0x28, 0xb8);
	video_palette_rgb(15, 0x18, 0x24, 0x30);

	video_palette_select(2, 2, 3, 0);
	video_palette_rgb(0, 0, 0, 0);
	video_palette_rgb(1, 0xd2, 0x51, 0x79);
	video_palette_rgb(2, 0x20, 0xc4, 0xc1);
	video_palette_rgb(3, 0xa6, 0xb9, 0x22);
	video_palette_rgb(4, 0x32, 0x75, 0xc8);
	video_palette_rgb(15, 0x18, 0x24, 0x30);
	video_palette_rgb(0x21, 0, 0, 0);
	video_palette_rgb(0x31, 0x72, 0x3c, 0x67);
	video_palette_rgb(0x32, 0x62, 0x95, 0xf9);
	video_palette_rgb(0x41, 0x28, 0xae, 0x49);
	video_palette_rgb(0x42, 0xbc, 0x66, 0x37);

	video_palette_select(3, 2, 3, 0);
	video_palette_rgb(5, 0xe8, 0x48, 0xaf);
}

static void extended_cells(byte mode)
{
	// All these are CHR16 cells in the first H640 row. GOTOX moves the
	// rendering position to 64 pixels from the character origin.
	volatile byte *screen = RAM(SCREEN80 + 20);
	volatile byte *color = COLOR(COLOR80 + 20);

	vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
	screen[0] = 64;
	screen[1] = 0;
	color[0] = mode == PROBE_NO_GOTOX ? 0 : M65_TEXT_ATTR_GOTOX;
	color[1] = 0;
	screen[2] = (byte)FCM_ID;
	screen[3] = FCM_ID >> 8;
	color[2] = 0;
	color[3] = 1;
	screen[4] = (byte)NCM_ID;
	screen[5] = NCM_ID >> 8;
	color[4] = mode == PROBE_NO_NCM ? 0 : M65_TEXT_ATTR_NCM;
	color[5] = 0x40;
	// FCLRHI switches all glyphs above $FF. Use low IDs for the row edges.
	for (byte row = 0; row < text80.rows; ++row)
	{
		RAM(SCREEN80)[row * text80.pitch + 1] = 0;
		RAM(SCREEN80)[row * text80.pitch + 159] = 0;
	}
	vic4.ctrl_a &= ~VIC3_CTRLA_CRAM2K;
}

static void show(byte mode, word origin_x, word origin_y)
{
	struct M65TextLayout layout = mode == DEMO_TEXT40 ? text40 : text80;
	byte shift = mode == DEMO_SHIFT ? 4 : 0;
	if (mode == PROBE_WRONG_PITCH)
		layout.pitch = 160;
	if (mode == PROBE_WRONG_COLPTR)
		layout.color_offset = DECOY_COLOR;
	if (mode == DEMO_EXTENDED || mode == PROBE_NO_GOTOX
		|| mode == PROBE_NO_FCM || mode == PROBE_NO_NCM)
	{
		extended_cells(mode);
		if (mode != PROBE_NO_FCM)
			layout.flags |= M65_TEXT_FCLRHI;
	}

	video_text_set(&layout);
	video_text_origin_set(origin_x + shift, origin_y + shift);
	video_charset_set(CHARSET);
	video_sprite_table16_set(mode == PROBE_WRONG_SPRITE_TABLE ? DECOY_TABLE : SPRITE_TABLE);
	video_palette_select(2, mode == PROBE_WRONG_PALETTE ? 1 : 2, 3, 0);

	vic4.color_border = 15;
	vic4.color_back = 0;
	vic4.spr_msbx = 0;
	vic4.spr_xsmsbs = 0;
	vic4.spr_ymsbs = 0;
	vic4.spr_ysmsbs = 0;
	vic4.spr_expand_x = 0;
	vic4.spr_expand_y = 0;
	vic4.spr_multi = 0;
	vic4.spr_priority = 0;
	vic4.spr_hgt_en = 0;
	vic4.spr_x64_en = 0;
	vic4.spr16_en = 0;
	vic4.spr_v400_en = 0;
	vic4.spr_alpha_en = 0;
	vic4.spr_yadj = 0;
	vic4.spr_color[0] = 5;
	vic4.spr_pos[0].x = 160;
	vic4.spr_pos[0].y = 120;
	vic4.spr_enable = 1;
	vic4_raster_ctrl_write(0x1b);
}

int main(void)
{
	word origin_x, origin_y;

	// This demo owns the display and IRQ state until reset.
	__asm { sei }
	io_select_mega65();
	vic4.spr_enable = 0;
	vic4.ctrl_c = VIC4_CTRLC_VFAST;
	vic4.sidebdr_hi |= VIC4_SIDEBDR_HI_HOTREG;
	vic4_raster_ctrl_write(0x1b);
	vic4.ctrl2 = 0x08;
	vic4.ctrl_b = VIC3_CTRLB_FAST;
	origin_x = vic4.textxpos_lo | ((word)(vic4.textxpos_hi & VIC4_TEXTXPOS_HI_MASK) << 8);
	origin_y = vic4.textypos_lo | ((word)(vic4.textypos_hi & VIC4_TEXTYPOS_HI_MASK) << 8);
	vic4.textxpos_hi &= VIC4_TEXTXPOS_HI_MASK;
	vic4.textypos_hi &= VIC4_TEXTYPOS_HI_MASK;
	vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
	vic4_raster_ctrl_write(0x0b);
	prepare_data();
	prepare_palette();

#ifdef P2_PROBE_MODE
	show(P2_PROBE_MODE, origin_x, origin_y);
	*RAM(0x1600) = 0x5a;
	for (;;)
		;
#else
	show(DEMO_TEXT40, origin_x, origin_y);
	for (;;)
	{
		byte key = input_key_peek();
		if (key)
			input_key_pop();
		if (key >= '1' && key <= '4')
		{
			vic4_raster_ctrl_write(0x0b);
			prepare_data();
			// 1 = H320, 2 = H640, 3 = FCM/NCM/RRB, 4 = origin shift.
			show(key - '1', origin_x, origin_y);
		}
	}
#endif
}
