#ifndef STORAGE_CHARSET_VIEW_H
#define STORAGE_CHARSET_VIEW_H

#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/video.h>
#include <stdio.h>
#include <string.h>

#define CHARSET_SIZE 2048
#define ROW_SIZE 40
#define CELLS 1000

static int show_charset(word charset, word screen, bool greeting)
{
    static byte cells[CELLS];
    static byte old_colors[CELLS];
    static const byte message[] = { 8, 5, 12, 12, 15, 32, 23, 15, 18, 12, 4 };
    static volatile byte *const registers[] = {
        &vic4.ctrl_b, &vic4.ctrl_c, &vic4.chr_xscale, &vic4.chr_yscale,
        &vic4.chr_count, &vic4.disp_rows,
        (volatile byte *)&vic4.line_step, (volatile byte *)&vic4.line_step + 1,
        &vic4.scrnptr_lo, &vic4.scrnptr_hi, &vic4.scrnptr_bank, &vic4.scrnptr_mb,
        (volatile byte *)&vic4.colptr, (volatile byte *)&vic4.colptr + 1,
        &vic4.charptr_lo, &vic4.charptr_hi, &vic4.charptr_bank, &vic4.color_back,
    };
    byte old_registers[sizeof(registers) / sizeof(registers[0])];
    volatile byte *const color_ram = (volatile byte *)0xd800;
    struct M65TextLayout layout = { screen, 0, ROW_SIZE, ROW_SIZE, 25, 0 };

    if (greeting)
    {
        memset(cells, 0x20, sizeof(cells));
        for (byte row = 0; row < 10; ++row)
        {
            cells[row * ROW_SIZE] = 0x30 + row;
            memcpy(cells + row * ROW_SIZE + 2, message, sizeof(message));
        }
    }
    else
    {
        for (word i = 0; i < CELLS; ++i)
            cells[i] = (byte)i;
    }

    if (!dma_memory_copy(screen, (word)cells, sizeof(cells)))
        return 1;
    __asm {
        php
        sei
    }
    byte old_hotreg = vic4.sidebdr_hi;
    vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
    for (byte n = 0; n < sizeof(old_registers); ++n)
        old_registers[n] = *registers[n];
    for (word n = 0; n < CELLS; ++n)
    {
        old_colors[n] = color_ram[n];
        color_ram[n] = 1;
    }
    while (controls_key_read())
        ;

    video_text_set(&layout);
    video_charset_set(charset);
    vic4.color_back = 0;
    while (controls_key_read() != 13)
        ;

    for (word n = 0; n < CELLS; ++n)
        color_ram[n] = old_colors[n];
    for (byte n = 0; n < sizeof(old_registers); ++n)
        *registers[n] = old_registers[n];
    vic4.sidebdr_hi = old_hotreg;
    __asm {
        plp
    }
    puts("CHARSET SHOWN");
    return 0;
}

#endif
