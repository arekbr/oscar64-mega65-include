#include "video.h"

#define CHIP_END 0x60000ul
#define COLOR_END 0x8000ul
#define TEXT_FORMAT (M65_TEXT_CHR16 | M65_TEXT_FCLRLO | M65_TEXT_FCLRHI)

static void disable_hotreg(void)
{
	vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
}

bool video_text_set(const struct M65TextLayout *layout)
{
	word row_bytes;
	unsigned long span;
	byte mode;

	if (!layout || (layout->columns != 40 && layout->columns != 80)
		|| !layout->rows || layout->rows > 25 || (layout->flags & ~TEXT_FORMAT))
		return false;

	row_bytes = layout->columns;
	if (layout->flags & M65_TEXT_CHR16)
		row_bytes *= 2;
	if (layout->pitch < row_bytes)
		return false;

	span = (unsigned long)(layout->rows - 1) * layout->pitch + row_bytes;
	// Use a strict upper bound to avoid a constant-folding bug in Oscar64 156307c.
	if (layout->screen_address > CHIP_END - 1 || span > CHIP_END - layout->screen_address
		|| (unsigned long)layout->color_offset + span > COLOR_END)
		return false;

	disable_hotreg();
	mode = vic4.ctrl_b & ~(VIC3_CTRLB_H640 | VIC3_CTRLB_H1280 | VIC3_CTRLB_V400
		| VIC3_CTRLB_BPM | VIC3_CTRLB_MONO | VIC3_CTRLB_INT);
	if (layout->columns == 80)
		mode |= VIC3_CTRLB_H640;
	vic4.ctrl_b = mode;
	vic4.ctrl_c = (vic4.ctrl_c & ~TEXT_FORMAT) | layout->flags;
	vic4.chr_xscale = 120;
	vic4.chr_yscale = 0;
	vic4.chr_count = layout->columns;
	vic4.disp_rows = layout->rows - 1;
	vic4.line_step = layout->pitch;
	vic4.scrnptr_lo = (byte)layout->screen_address;
	vic4.scrnptr_hi = (byte)(layout->screen_address >> 8);
	vic4.scrnptr_bank = (byte)(layout->screen_address >> 16);
	vic4.scrnptr_mb &= ~(VIC4_SCRNPTR_MB_MASK | VIC4_SCRNPTR_CHRCOUNT_HI
		| VIC4_SCRNPTR_EXGLYPH);
	vic4.colptr = layout->color_offset;
	return true;
}

bool video_text_origin_set(word x, word y)
{
	if (x > 0xfff || y > 0xfff)
		return false;

	disable_hotreg();
	vic4.textxpos_lo = (byte)x;
	vic4.textxpos_hi = (vic4.textxpos_hi & ~VIC4_TEXTXPOS_HI_MASK) | (byte)(x >> 8);
	vic4.textypos_lo = (byte)y;
	vic4.textypos_hi = (vic4.textypos_hi & ~VIC4_TEXTYPOS_HI_MASK) | (byte)(y >> 8);
	return true;
}

bool video_charset_set(unsigned long address)
{
	if (address >= CHIP_END)
		return false;

	disable_hotreg();
	vic4.charptr_lo = (byte)address;
	vic4.charptr_hi = (byte)(address >> 8);
	vic4.charptr_bank = (byte)(address >> 16);
	return true;
}

bool video_palette_select(byte cpu, byte text, byte sprites, byte alternate)
{
	if (cpu > 3 || text > 3 || sprites > 3 || alternate > 3)
		return false;
	vic4.palsel = (cpu << 6) | (text << 4) | (sprites << 2) | alternate;
	return true;
}

static byte swap_nibbles(byte value)
{
	return (value << 4) | (value >> 4);
}

void video_palette_rgb(byte index, byte red, byte green, byte blue)
{
	vic4_palette.red[index] = swap_nibbles(red & 0xfe);
	vic4_palette.green[index] = swap_nibbles(green);
	vic4_palette.blue[index] = swap_nibbles(blue);
}

bool video_sprite_table16_set(unsigned long address)
{
	if (address >= CHIP_END || (address & 15))
		return false;

	disable_hotreg();
	vic4.sprptr_lo = (byte)address;
	vic4.sprptr_hi = (byte)(address >> 8);
	vic4.sprptr_bank = VIC4_SPRPTR_PTR16 | (byte)(address >> 16);
	return true;
}

bool video_sprite_pointer_write(volatile byte *table, byte sprite, unsigned long address)
{
	if (!table || sprite >= 8 || address >= CHIP_END || (address & 63))
		return false;

	word pointer = (word)(address >> 6);
	table[sprite * 2] = (byte)pointer;
	table[sprite * 2 + 1] = (byte)(pointer >> 8);
	return true;
}
