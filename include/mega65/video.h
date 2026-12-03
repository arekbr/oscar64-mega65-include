#ifndef MEGA65_VIDEO_H
#define MEGA65_VIDEO_H

#include "vic4.h"

// Format bits for M65TextLayout.flags.
#define M65_TEXT_CHR16 VIC4_CTRLC_CHR16
#define M65_TEXT_FCLRLO VIC4_CTRLC_FCLRLO
#define M65_TEXT_FCLRHI VIC4_CTRLC_FCLRHI

// High byte at the first Color RAM address of a CHR16 cell.
#define M65_TEXT_ATTR_NCM   0x08
#define M65_TEXT_ATTR_GOTOX 0x10

struct M65TextLayout
{
	unsigned long	screen_address; // physical Chip RAM address
	word		color_offset;   // relative to physical $FF80000
	word		pitch;          // bytes per row in both buffers
	byte		columns;        // 40 or 80
	byte		rows;           // 1 through 25, display register receives rows - 1
	byte		flags;          // M65_TEXT_*
};

// Call with MEGA65 I/O visible and with exclusive ownership of the affected
// VIC-IV registers. Layout, origin, charset and sprite table leave HOTREG off.
// Update multi-byte settings while the display is quiescent to avoid tearing.
// Invalid arguments return false before writes to MMIO or caller buffers.

// Set H320 or H640 and V200 text fetch. Start with standard text controls
// ($D011, $D016) and CHARY16 clear ($D07A). The origin and borders are used
// as currently set. CHR16 consumes two bytes per cell. Scale is 120/0.
bool video_text_set(const struct M65TextLayout *layout);

// Set the character generator origin in VIC-IV physical raster coordinates.
bool video_text_origin_set(word x, word y);

// Base for 1-bit glyphs, byte-granular. Keep all used glyphs in Chip RAM.
// FCM/NCM data uses glyph_id * 64 instead.
bool video_charset_set(unsigned long address);

// Select the four independent palette bank numbers (0 through 3).
// Set VIC3_CTRLA_PAL for RAM palette colors 0 through 15.
bool video_palette_select(byte cpu, byte text, byte sprites, byte alternate);

// Write RGB intensities to the current CPU palette bank. Red has seven bits
// of effective precision, so the low intensity bit is discarded.
void video_palette_rgb(byte index, byte red, byte green, byte blue);

// Select a 16-byte aligned, eight-entry table in physical Chip RAM.
bool video_sprite_table16_set(unsigned long address);

// Write a little-endian pointer for sprite 0 through 7 into a CPU-visible
// table. The image is a 64-byte-aligned physical Chip RAM address.
bool video_sprite_pointer_write(volatile byte *table, byte sprite, unsigned long address);

#pragma compile("video.c")

#endif
