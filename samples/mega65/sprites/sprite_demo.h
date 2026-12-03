#ifndef MEGA65_SPRITE_DEMO_H
#define MEGA65_SPRITE_DEMO_H

#include <mega65/controls.h>
#include <mega65/raster.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/video.h>
#include <string.h>

#pragma region(main, 0x2080, 0x9c00, , , {code, data, bss, heap, stack})

#define DEMO_SCREEN 0x9c00
#define DEMO_POINTERS ((volatile byte *)0x9ff0)

static void sprite_demo_init(byte background, byte multicolor, byte expand)
{
    static const struct M65TextLayout layout = {DEMO_SCREEN, 0, 40, 40, 25, 0};
    m65_take_machine();
    vic4.ctrl_b = VIC3_CTRLB_FAST;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    memset((char *)DEMO_SCREEN, 0x20, 1000);
    video_text_set(&layout);
    video_charset_set(0x1000);
    video_sprite_table16_set((word)DEMO_POINTERS);
    vic4.color_back = background;
    vic4.color_border = background;
    m65_sprite_standard();
    vic4.spr_multi = multicolor;
    vic4.spr_expand_x = expand;
    vic4.spr_expand_y = expand;
    vic4.spr16_en = 0;
    vic4.spr_alpha_en = 0;
    vic4.spr_msbx = 0;
    vic4.spr_xsmsbs = 0;
    vic4.textxpos_hi &= VIC4_TEXTXPOS_HI_MASK;
    vic4.textypos_hi &= VIC4_TEXTYPOS_HI_MASK;
    vic4.spr_yadj = 0;
}

static void sprite_demo_ready(void)
{
#ifdef M65_SPRITE_TEST
    *(volatile byte *)0x1600 = 1;
#endif
}

#endif
