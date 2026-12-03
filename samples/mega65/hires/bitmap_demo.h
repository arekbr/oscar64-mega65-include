#ifndef MEGA65_BITMAP_DEMO_H
#define MEGA65_BITMAP_DEMO_H

#include <mega65/bitmap.h>
#include <mega65/controls.h>
#include <mega65/io.h>

// Default palette indices used by these software-rendered examples.
enum {
	VCOL_BLACK = 0,
	VCOL_WHITE = 1,
	VCOL_RED = 2,
	VCOL_PURPLE = 4,
	VCOL_GREEN = 5,
	VCOL_BLUE = 6,
	VCOL_YELLOW = 7,
	VCOL_ORANGE = 8,
	VCOL_DARK_GREY = 11,
	VCOL_MED_GREY = 12,
	VCOL_LT_GREEN = 13,
	VCOL_LT_BLUE = 14,
	VCOL_LT_GREY = 15,
};

// Native BASIC 65 SYS supplies RAM at $8000–$BFFF. Reserve screen memory
// above the code, data and C stack and put the bitmap at $A000.
#ifdef M65_LARGE_BITMAP_DEMO
#pragma region(main, 0x2080, 0x9c00, , , {code, data, bss, heap, stack})
#define DEMO_ATTRIBUTES 0x9c00
#else
#pragma region(main, 0x2080, 0x8400, , , {code, data, bss, heap, stack})
#define DEMO_ATTRIBUTES 0x8400
#endif

// The upstream drawing code uses 40x25 character cells, compatible with
// VIC-IV BMM. This adapter keeps its software renderer and takes over
// the display and keyboard queue until reset.
static void demo_begin(void)
{
	__asm { sei }
	io_select_mega65();
	vic4.ctrl_a &= ~(VIC3_CTRLA_ROMA | VIC3_CTRLA_ROM8 | VIC3_CTRLA_CRAM2K);
	vic4.ctrl_c = VIC4_CTRLC_VFAST;
	vic4.spr_enable = 0;
	vic4.sidebdr_hi |= VIC4_SIDEBDR_HI_HOTREG;
	vic4_raster_ctrl_write(0x1b);
	vic4.ctrl2 = 8;
	vic4.ctrl_b = VIC3_CTRLB_FAST;
}

static void demo_mark(byte phase)
{
#ifdef M65_SAMPLE_TEST
	*(volatile byte *)0x1600 = phase;
#endif
}

static byte demo_key(void)
{
	byte key;
	do
		key = controls_key_read();
	while (!key);
	return key;
}

static void demo_checkpoint(byte phase)
{
#ifdef M65_SAMPLE_TEST
	demo_mark(phase);
	demo_key();
#endif
}

static void demo_end(void)
{
	demo_mark(0x5a);
	for (;;)
		;
}

#endif
