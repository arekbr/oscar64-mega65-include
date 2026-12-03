#include "sprites.h"
#include "vic4.h"

void m65_sprite_standard(void)
{
    vic4.spr_enable = 0;
    vic4.ctrl_c &= (byte)~VIC4_CTRLC_SPRH640;
    vic4.spr_v400_en = 0;
    vic4.spr_ymsbs = 0;
    vic4.spr_ysmsbs = 0;
    vic4.spr_expand_x = 0;
    vic4.spr_expand_y = 0;
    vic4.spr_hgt_en = 0;
    vic4.spr_x64_en = 0;
    vic4.spr_xsmsbs = 0;
    vic4.spr16_en = 0;
    vic4.spr_alpha_en = 0;
    vic4.spr_priority = 0;
    vic4.spr_multi = 0;
    vic4.tbdrpos_hi &= VIC4_TBDRPOS_HI_MASK;
    vic4.bbdrpos_hi &= VIC4_BBDRPOS_HI_MASK;
    vic4.textxpos_hi &= VIC4_TEXTXPOS_HI_MASK;
    vic4.textypos_hi &= VIC4_TEXTYPOS_HI_MASK;
    vic4.rascmp_hi &= (byte)~VIC4_RASCMP_HI_SPTRCONT;
}

bool m65_sprite_move(byte sprite, word x, byte y)
{
    if (sprite >= 8 || x >= 512)
        return false;

    byte mask = 1 << sprite;
    byte high_x = vic4.spr_msbx & (byte)~mask;
    if (x & 0x100)
        high_x |= mask;
    vic4.spr_pos[sprite].x = (byte)x;
    vic4.spr_pos[sprite].y = y;
    vic4.spr_msbx = high_x;
    return true;
}

static void set_sprite_flag(volatile byte *reg, byte mask, bool on)
{
    byte value = *reg & (byte)~mask;
    *reg = on ? value | mask : value;
}

bool m65_sprite_configure(byte sprite, word x, byte y, byte color, byte flags)
{
    if (flags & (byte)~(M65_SPRITE_MULTICOLOR | M65_SPRITE_EXPAND_X | M65_SPRITE_EXPAND_Y))
        return false;
    if (!m65_sprite_move(sprite, x, y))
        return false;

    byte mask = 1 << sprite;
    vic4.spr_color[sprite] = color;
    set_sprite_flag(&vic4.spr_multi, mask, (flags & M65_SPRITE_MULTICOLOR) != 0);
    set_sprite_flag(&vic4.spr_expand_x, mask, (flags & M65_SPRITE_EXPAND_X) != 0);
    set_sprite_flag(&vic4.spr_expand_y, mask, (flags & M65_SPRITE_EXPAND_Y) != 0);
    return true;
}

bool m65_sprite_show(byte sprite, bool enabled)
{
    if (sprite >= 8)
        return false;
    set_sprite_flag(&vic4.spr_enable, 1 << sprite, enabled);
    return true;
}
