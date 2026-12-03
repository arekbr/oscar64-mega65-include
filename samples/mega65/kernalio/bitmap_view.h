#ifndef STORAGE_BITMAP_VIEW_H
#define STORAGE_BITMAP_VIEW_H

#include <mega65/controls.h>
#include <mega65/video.h>

// Native SYS maps these parts of bank 0 as RAM. Keep the program and its
// C stack below the screen attributes and eight-KiB-aligned bitmap.
#pragma region(main, 0x2080, 0x9000, , , {code, data, bss, heap, stack})

#define BITMAP ((byte *)0xa000)
#define SCREEN_COLORS ((byte *)0x9000)
#define COLOR_RAM ((volatile byte *)0xd800)
#define BITMAP_SIZE 8000
#define CELL_COUNT 1000

static void show_bitmap(const byte *extra_colors)
{
    static volatile byte *const registers[] = {
        &vic4.ctrl1, &vic4.ctrl2, &vic4.ctrl_b, &vic4.ctrl_c,
        &vic4.chr_xscale, &vic4.chr_yscale, &vic4.chr_count, &vic4.disp_rows,
        (volatile byte *)&vic4.line_step, (volatile byte *)&vic4.line_step + 1,
        &vic4.scrnptr_lo, &vic4.scrnptr_hi, &vic4.scrnptr_bank, &vic4.scrnptr_mb,
        (volatile byte *)&vic4.colptr, (volatile byte *)&vic4.colptr + 1,
        &vic4.charptr_lo, &vic4.charptr_hi, &vic4.charptr_bank,
        &vic4.rascmp_lo, &vic4.rascmp_hi, &vic4.color_back,
    };
    byte saved[sizeof(registers) / sizeof(registers[0])];
    static byte saved_colors[CELL_COUNT];
    static struct M65TextLayout layout = { 0x9000, 0, 40, 40, 25, 0 };

    __asm {
        php
        sei
    }
    byte old_hotreg = vic4.sidebdr_hi;
    vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
    for (byte i = 0; i < sizeof(saved); ++i)
        saved[i] = *registers[i];
    if (extra_colors)
    {
        for (word i = 0; i < CELL_COUNT; ++i)
        {
            saved_colors[i] = COLOR_RAM[i];
            COLOR_RAM[i] = extra_colors[i];
        }
    }
    while (controls_key_read())
        ;

    video_text_set(&layout);
    video_charset_set(0xa000);
    vic4.rascmp_hi &= ~VIC4_RASCMP_HI_CHARY16;
    vic4.ctrl2 = VIC4_CTRL2_COLS40 | (extra_colors ? VIC4_CTRL2_MULTICOLOR : 0);
    vic4.color_back = 0;
    vic4_raster_ctrl_write(VIC4_CTRL1_BITMAP | VIC4_CTRL1_DISPLAY | VIC4_CTRL1_ROWS25 | 3);
    while (controls_key_read() != 13)
        ;

    if (extra_colors)
        for (word i = 0; i < CELL_COUNT; ++i)
            COLOR_RAM[i] = saved_colors[i];
    for (byte i = 0; i < sizeof(saved); ++i)
        *registers[i] = saved[i];
    vic4.sidebdr_hi = old_hotreg;
    __asm {
        plp
    }
}

#endif
