#include <mega65/raster.h>
#include <mega65/sprites.h>
#include <mega65/video.h>
#include <string.h>
#include <mega65/standalone.h>

#define DISPLAY_RAM 0x4000
#define SPRITE_TABLE 0x4400
#define SPRITE_DATA 0x4480
#define BOTTOM_OPEN 560

static const byte bear[] = {
    #embed "friendlybear.bin"
};

int main(void)
{
    m65_take_machine();

    const struct M65TextLayout layout = {DISPLAY_RAM, 0, 40, 40, 25, 0};
    memset((byte *)DISPLAY_RAM, 0x20, 1000);
    if (!video_text_set(&layout) || !video_sprite_table16_set(SPRITE_TABLE))
        return 1;
    vic4.ctrl_c &= (byte)~VIC4_CTRLC_SPRH640;
    vic4.spr_enable = 0;
    vic4.spr_v400_en = 0;
    vic4.spr_ymsbs = 0;
    vic4.spr_ysmsbs = 0;
    vic4.spr_expand_x = 0;
    vic4.spr_expand_y = 0;
    vic4.spr_hgt_en = 0;
    vic4.spr_x64_en = 0;
    vic4.spr_priority = 0;
    vic4.spr_multi = 0xaa;
    vic4.spr_mcolor0 = 9;
    vic4.spr_mcolor1 = 1;
    vic4.color_back = 6;
    vic4.color_border = 14;

    memcpy((byte *)SPRITE_DATA, bear, sizeof(bear));
    for (byte i = 0; i < 8; ++i) {
        video_sprite_pointer_write((volatile byte *)SPRITE_TABLE, i,
                                   SPRITE_DATA + ((i & 1) ? 0 : 64));
        vic4.spr_color[i] = (i & 1) ? 8 : 0;
    }

#ifndef P8_BORDER_CLOSED
    // Open the lower border through VIC-IV geometry.
    vic4.bbdrpos_lo = (byte)BOTTOM_OPEN;
    vic4.bbdrpos_hi = (vic4.bbdrpos_hi & (byte)~VIC4_BBDRPOS_HI_MASK) |
                     (BOTTOM_OPEN >> 8);
#endif
    vic4.spr_enable = 0xff;

    for (byte i = 0;; ++i) {
        for (byte pair = 0; pair < 4; ++pair) {
            word x = 100 + 40 * pair;
            byte y = i * (pair + 1);
            m65_sprite_move(2 * pair, x, y);
            m65_sprite_move(2 * pair + 1, x, y);
        }
        m65_raster_wait_frame();
    }
}
