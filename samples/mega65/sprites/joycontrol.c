// Native port of Oscar64 samples/sprites/joycontrol.c (156307c).
#include "sprite_demo.h"

static const byte bear[128] = {
    #embed "friendlybear.bin"
};
static byte images[128];
#pragma align(images, 64)

int main(void)
{
    sprite_demo_init(6, 0, 0);
    memcpy(images, bear, sizeof(images));
    video_sprite_pointer_write(DEMO_POINTERS, 0, (word)images + 64);
    video_sprite_pointer_write(DEMO_POINTERS, 1, (word)images);
    word x = 160;
    byte y = 100;
    m65_sprite_configure(0, x, y, 0, 0);
    m65_sprite_configure(1, x, y, 8, M65_SPRITE_MULTICOLOR);
    vic4.spr_mcolor0 = 9;
    vic4.spr_mcolor1 = 1;
    m65_sprite_show(0, true);
    m65_sprite_show(1, true);
    cia1.ddra &= (byte)~CIA_JOY_MASK;
    sprite_demo_ready();

    for (;;) {
        byte joystick = controls_joystick2();
        if (joystick & CIA_JOY_LEFT && x > 24)
            --x;
        if (joystick & CIA_JOY_RIGHT && x < 320)
            ++x;
        if (joystick & CIA_JOY_UP && y > 50)
            --y;
        if (joystick & CIA_JOY_DOWN && y < 230)
            ++y;
        m65_sprite_move(0, x, y);
        m65_sprite_move(1, x, y);
        m65_raster_wait_frame();
    }
    return 0;
}
