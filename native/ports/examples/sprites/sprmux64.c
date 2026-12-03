#include "sprite_mux_demo.h"

static const sbyte costab[256] = {
	30, 30, 30, 30, 30, 30, 30, 30, 29, 29, 29, 29, 29, 28, 28, 28, 28, 27, 27, 27, 26, 26, 26, 25, 25, 25, 24, 24, 23, 23, 22, 22, 
	21, 21, 20, 20, 19, 18, 18, 17, 17, 16, 15, 15, 14, 13, 13, 12, 11, 11, 10, 9, 9, 8, 7, 7, 6, 5, 4, 4, 3, 2, 1, 1, 
	0, -1, -1, -2, -3, -4, -4, -5, -6, -7, -7, -8, -9, -9, -10, -11, -11, -12, -13, -13, -14, -15, -15, -16, -17, -17, -18, -18, -19, -20, -20, 
	-21, -21, -22, -22, -23, -23, -24, -24, -25, -25, -25, -26, -26, -26, -27, -27, -27, -28, -28, -28, -28, -29, -29, -29, -29, -29, -30, -30, -30, -30, -30, -30, -30, 
	-30, -30, -30, -30, -30, -30, -30, -30, -29, -29, -29, -29, -29, -28, -28, -28, -28, -27, -27, -27, -26, -26, -26, -25, -25, -25, -24, -24, -23, -23, -22, -22, 
	-21, -21, -20, -20, -19, -18, -18, -17, -17, -16, -15, -15, -14, -13, -13, -12, -11, -11, -10, -9, -9, -8, -7, -7, -6, -5, -4, -4, -3, -2, -1, -1, 
	0, 1, 1, 2, 3, 4, 4, 5, 6, 7, 7, 8, 9, 9, 10, 11, 11, 12, 13, 13, 14, 15, 15, 16, 17, 17, 18, 18, 19, 20, 20, 
	21, 21, 22, 22, 23, 23, 24, 24, 25, 25, 25, 26, 26, 26, 27, 27, 27, 28, 28, 28, 28, 29, 29, 29, 29, 29, 30, 30, 30, 30, 30, 30, 30
};

static const byte spriteset[64] = {
    #embed "ballsprite.bin"
};
#pragma align(spriteset, 64)

static void arrange_row(byte row, byte phase, word image)
{
    int step = costab[phase];
    int xpos0 = 172 - (step >> 1);
    int xpos1 = 172 + (step >> 1);
    word positions[8];
    #pragma unroll(full)
    for (byte i = 0; i < 4; ++i) {
        positions[3 - i] = xpos0;
        positions[4 + i] = xpos1;
        xpos0 -= step;
        xpos1 += step;
    }

    for (byte i = 0; i < 8; ++i) {
        byte index = phase & 0x80 ? i : 7 - i;
        struct M65VirtualSprite *sprite = demo_sprites + row * 8 + i;
        sprite->x = positions[index];
        sprite->y = 52 + 25 * row;
        sprite->image = image;
        sprite->color = 8 + index;
    }
}

int main(void)
{
    sprite_demo_init(0, 255, 0);
    vic4.spr_mcolor0 = 0;
    vic4.spr_mcolor1 = 1;
    word image = (word)spriteset / 64;
    byte phase = 0;
    for (;;) {
        for (byte row = 0; row < 8; ++row)
            arrange_row(row, phase + 11 * row, image);
        show_sprites(64, 21);
        if (phase == 80) sprite_phase(1, phase);
        if (phase == 100) sprite_phase(2, phase);
        phase += 5;
    }
    return 0;
}
