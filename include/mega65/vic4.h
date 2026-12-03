#ifndef MEGA65_VIC4_H
#define MEGA65_VIC4_H

#include <c64/types.h>

// VIC-II, VIC-III and VIC-IV registers at $D000-$D07F.
//
// VIC-III fields require C65 or MEGA65 I/O. VIC-IV fields require MEGA65 I/O.
// See io_select_mega65 in mega65/io.h. Several registers
// read something different from what a write sets; these are marked
// (R) and (W).  Fields that share a byte with other functions are plain
// bytes; use the masks below and keep the bits you do not change.
// Multi-byte values are little-endian.

// Display control at $D011 and $D016.
#define VIC4_CTRL1_ROWS25       0x08
#define VIC4_CTRL1_DISPLAY      0x10
#define VIC4_CTRL1_BITMAP       0x20
#define VIC4_CTRL2_COLS40       0x08
#define VIC4_CTRL2_MULTICOLOR   0x10

// $D030 in the C64 personality enables the C128-compatible 2 MHz mode.
#define VIC2_CTRLA_FAST			0x01

// $D030 VIC-III control A (C65/MEGA65 personality)
#define VIC3_CTRLA_CRAM2K		0x01	// colour RAM window extends over $DC00-$DFFF
#define VIC3_CTRLA_EXTSYNC		0x02
#define VIC3_CTRLA_PAL			0x04	// palette RAM (1) or ROM (0) for colours 0-15
#define VIC3_CTRLA_ROM8			0x08	// C65 ROM at $8000
#define VIC3_CTRLA_ROMA			0x10	// C65 ROM at $A000
#define VIC3_CTRLA_ROMC			0x20	// C65 ROM at $C000
#define VIC3_CTRLA_CROM9		0x40
#define VIC3_CTRLA_ROME			0x80	// C65 ROM at $E000

// $D031 VIC-III control B
#define VIC3_CTRLB_INT			0x01	// interlace
#define VIC3_CTRLB_MONO			0x02
#define VIC3_CTRLB_H1280		0x04
#define VIC3_CTRLB_V400			0x08
#define VIC3_CTRLB_BPM			0x10	// bitplane mode
#define VIC3_CTRLB_ATTR			0x20	// extended attributes, 8 bit colours
#define VIC3_CTRLB_FAST			0x40	// C65 3.5MHz
#define VIC3_CTRLB_H640			0x80	// 80 column / 640 pixel mode

// $D049, $D04B, $D04D, $D04F: upper bits of the border and text positions
#define VIC4_TBDRPOS_HI_MASK	0x0f
#define VIC4_BBDRPOS_HI_MASK	0x0f
#define VIC4_TEXTXPOS_HI_MASK	0x0f
#define VIC4_TEXTYPOS_HI_MASK	0x0f

// $D051 (R) horizontal raster position MSB, shared with RRB flags
#define VIC4_XPOS_HI_MASK		0x3f
#define VIC4_XPOS_HI_DBLRR		0x40
#define VIC4_XPOS_HI_NORRDEL	0x80

// $D053 physical raster MSB (R), shared with video output flags
#define VIC4_FNRASTER_HI_MASK	0x07
#define VIC4_FNRASTER_HI_UPSCALE	0x20
#define VIC4_FNRASTER_HI_SHDEMU	0x40
#define VIC4_FNRASTER_HI_FNRST	0x80	// (R) compare source: 1 = VIC-II raster

// $D054 VIC-IV control C
#define VIC4_CTRLC_CHR16		0x01	// two screen bytes per character
#define VIC4_CTRLC_FCLRLO		0x02	// full colour for character numbers <= $FF
#define VIC4_CTRLC_FCLRHI		0x04	// full colour for character numbers > $FF
#define VIC4_CTRLC_SMTH			0x08
#define VIC4_CTRLC_SPRH640		0x10
#define VIC4_CTRLC_PALEMU		0x20
#define VIC4_CTRLC_VFAST		0x40	// 40.5MHz CPU
#define VIC4_CTRLC_ALPHEN		0x80

// $D05D side border width MSB, shared with raster flags
#define VIC4_SIDEBDR_HI_MASK	0x3f
#define VIC4_SIDEBDR_HI_RSTDELEN	0x40	// delay raster by one line
#define VIC4_SIDEBDR_HI_HOTREG	0x80	// VIC-II registers recalculate VIC-IV settings

// $D063 screen pointer bits 24-27, shared with row width and colour flags
#define VIC4_SCRNPTR_MB_MASK	0x0f
#define VIC4_SCRNPTR_CHRCOUNT_HI	0x30	// bits 8-9 of chrcount
#define VIC4_SCRNPTR_FCOLMCM	0x40
#define VIC4_SCRNPTR_EXGLYPH	0x80

// $D06E sprite pointer table bits 16-22, shared with the 16 bit pointer flag
#define VIC4_SPRPTR_BANK_MASK	0x7f
#define VIC4_SPRPTR_PTR16		0x80	// two byte pointers: physical address / 64

// $D06F first VIC-II raster line, shared with video standard flags
#define VIC4_RASLINE0_MASK		0x3f
#define VIC4_RASLINE0_VGAHDTV	0x40
#define VIC4_RASLINE0_NTSC		0x80

// $D070 palette bank selection
#define VIC4_PALSEL_ALT_MASK	0x03	// alternate bitmap/text palette
#define VIC4_PALSEL_SPR_MASK	0x0c	// sprite palette
#define VIC4_PALSEL_TEXT_MASK	0x30	// bitmap/text palette
#define VIC4_PALSEL_CPU_MASK	0xc0	// palette mapped at $D100-$D3FF

// $D073 alpha delay and raster height
#define VIC4_ALPHADELAY_MASK	0x0f
#define VIC4_RASTERHEIGHT_MASK	0xf0

// $D07A physical raster compare MSB, shared with other flags
#define VIC4_RASCMP_HI_MASK		0x07
#define VIC4_RASCMP_HI_SPTRCONT	0x08
#define VIC4_RASCMP_HI_CHARY16	0x10
#define VIC4_RASCMP_HI_EXTIRQS	0x40
#define VIC4_RASCMP_HI_FNRSTCMP	0x80	// 1 = compare in VIC-II rasters, 0 = physical

// $D07C bitplane bank and sync polarity
#define VIC4_BITPBANK_MASK		0x07
#define VIC4_BITPBANK_HSYNCP	0x10
#define VIC4_BITPBANK_VSYNCP	0x20

struct VIC4
{
	struct VIC4XY
	{
		volatile byte	x, y;
	}	spr_pos[8];				// $D000-$D00F
	volatile byte	spr_msbx;		// $D010
	volatile byte	ctrl1;			// $D011 (R) bit 7 raster bit 8, (W) bit 7 compare bit 8
	volatile byte	raster;			// $D012 (R) raster, (W) compare
	volatile byte	lpx, lpy;		// $D013-$D014
	volatile byte	spr_enable;		// $D015
	volatile byte	ctrl2;			// $D016
	volatile byte	spr_expand_y;	// $D017
	volatile byte	memptr;			// $D018
	volatile byte	intr_ctrl;		// $D019 (R) events, (W) 1 bits acknowledge
	volatile byte	intr_enable;	// $D01A
	volatile byte	spr_priority;	// $D01B
	volatile byte	spr_multi;		// $D01C
	volatile byte	spr_expand_x;	// $D01D
	volatile byte	spr_sprcol;		// $D01E (R) clears on read
	volatile byte	spr_backcol;	// $D01F (R) clears on read
	volatile byte	color_border;	// $D020
	volatile byte	color_back;		// $D021
	volatile byte	color_back1;	// $D022
	volatile byte	color_back2;	// $D023
	volatile byte	color_back3;	// $D024
	volatile byte	spr_mcolor0;	// $D025
	volatile byte	spr_mcolor1;	// $D026
	volatile byte	spr_color[8];	// $D027-$D02E

	volatile byte	key;			// $D02F I/O personality key, see mega65/io.h
	volatile byte	ctrl_a;			// $D030 VIC3_CTRLA_*
	volatile byte	ctrl_b;			// $D031 VIC3_CTRLB_*
	volatile byte	bp_enable;		// $D032
	volatile byte	bp_addr[8];		// $D033-$D03A
	volatile byte	bp_comp;		// $D03B
	volatile byte	bp_x;			// $D03C
	volatile byte	bp_y;			// $D03D
	volatile byte	bp_xoffset;		// $D03E
	volatile byte	bp_yoffset;		// $D03F
	volatile byte	bp_pix[8];		// $D040-$D047

	volatile byte	tbdrpos_lo;		// $D048 top border position
	volatile byte	tbdrpos_hi;		// $D049 VIC4_TBDRPOS_HI_MASK
	volatile byte	bbdrpos_lo;		// $D04A bottom border position
	volatile byte	bbdrpos_hi;		// $D04B VIC4_BBDRPOS_HI_MASK
	volatile byte	textxpos_lo;	// $D04C character generator X
	volatile byte	textxpos_hi;	// $D04D VIC4_TEXTXPOS_HI_MASK
	volatile byte	textypos_lo;	// $D04E character generator Y
	volatile byte	textypos_hi;	// $D04F VIC4_TEXTYPOS_HI_MASK
	volatile byte	xpos_lo;		// $D050 (R) horizontal raster position
	volatile byte	xpos_hi;		// $D051 VIC4_XPOS_HI_*
	volatile byte	fnraster_lo;	// $D052 (R) physical raster
	volatile byte	fnraster_hi;	// $D053 VIC4_FNRASTER_HI_*
	volatile byte	ctrl_c;			// $D054 VIC4_CTRLC_*
	volatile byte	spr_hgt_en;		// $D055
	volatile byte	spr_hgt;		// $D056
	volatile byte	spr_x64_en;		// $D057
	volatile word	line_step;		// $D058-$D059 bytes per text row
	volatile byte	chr_xscale;		// $D05A
	volatile byte	chr_yscale;		// $D05B
	volatile byte	sidebdr_lo;		// $D05C side border width
	volatile byte	sidebdr_hi;		// $D05D VIC4_SIDEBDR_HI_*
	volatile byte	chr_count;		// $D05E characters per row, bits 0-7
	volatile byte	spr_xsmsbs;		// $D05F
	volatile byte	scrnptr_lo;		// $D060 screen address bits 0-7
	volatile byte	scrnptr_hi;		// $D061 bits 8-15
	volatile byte	scrnptr_bank;	// $D062 bits 16-23
	volatile byte	scrnptr_mb;		// $D063 VIC4_SCRNPTR_*
	volatile word	colptr;			// $D064-$D065 colour RAM offset
	volatile byte	debug_66;		// $D066 debug, do not use
	volatile byte	debug_67;		// $D067 debug, do not use
	volatile byte	charptr_lo;		// $D068 character set address bits 0-7
	volatile byte	charptr_hi;		// $D069 bits 8-15
	volatile byte	charptr_bank;	// $D06A bits 16-23
	volatile byte	spr16_en;		// $D06B
	volatile byte	sprptr_lo;		// $D06C sprite pointer table bits 0-7
	volatile byte	sprptr_hi;		// $D06D bits 8-15
	volatile byte	sprptr_bank;	// $D06E VIC4_SPRPTR_*
	volatile byte	rasline0;		// $D06F VIC4_RASLINE0_*
	volatile byte	palsel;			// $D070 VIC4_PALSEL_*
	volatile byte	bp16_en;		// $D071
	volatile byte	spr_yadj;		// $D072
	volatile byte	alphadelay;		// $D073 VIC4_ALPHADELAY_MASK, VIC4_RASTERHEIGHT_MASK
	volatile byte	spr_alpha_en;	// $D074
	volatile byte	spr_alpha_val;	// $D075
	volatile byte	spr_v400_en;	// $D076
	volatile byte	spr_ymsbs;		// $D077
	volatile byte	spr_ysmsbs;		// $D078
	volatile byte	rascmp_lo;		// $D079 physical raster compare bits 0-7
	volatile byte	rascmp_hi;		// $D07A VIC4_RASCMP_HI_*
	volatile byte	disp_rows;		// $D07B text rows displayed
	volatile byte	bitpbank;		// $D07C VIC4_BITPBANK_*
	volatile byte	debug_7d[3];	// $D07D-$D07F debug, do not use
};

// Palette RAM, 256 entries per component at $D100, $D200 and $D300.
// The bank visible to the CPU is selected by VIC4_PALSEL_CPU_MASK.
struct VIC4Palette
{
	volatile byte	red[256];		// $D100-$D1FF
	volatile byte	green[256];		// $D200-$D2FF
	volatile byte	blue[256];		// $D300-$D3FF
};

#define vic4			(*((struct VIC4 *)0xd000))
#define vic4_palette	(*((struct VIC4Palette *)0xd100))

// $D011 bit 7 reads raster bit 8 and writes compare bit 8. The caller
// supplies the complete write value, including the display control bits.
#define vic4_raster_ctrl_read()         ((byte)vic4.ctrl1)
#define vic4_raster_ctrl_write(value)   (vic4.ctrl1 = (byte)(value))
#define vic4_raster_low_read()          ((byte)vic4.raster)
#define vic4_raster_compare_low(value)  (vic4.raster = (byte)(value))

// $D019 is write-one-to-clear. Acknowledge only the supplied sources.
#define vic4_irq_status()               ((byte)vic4.intr_ctrl)
#define vic4_irq_ack(sources)           (vic4.intr_ctrl = (byte)(sources))

#endif
