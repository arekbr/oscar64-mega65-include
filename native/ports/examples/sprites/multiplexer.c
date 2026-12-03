#include "sprite_mux_demo.h"
#include <math.h>

static const byte spriteset[1024] = {
    #embed "digitsprites.bin"
};
#pragma align(spriteset, 64)

// sinus table for circular movement

int		sintab[128];

int main(void)
{
    sprite_demo_init(0, 0, 0);
    for (int i = 0; i < 128; ++i)
        sintab[i] = (int)(70 * sin(i * PI / 64));

    word image = (word)spriteset / 64;
    for (byte i = 0; i < 16; ++i) {
        demo_sprites[i].image = image + i;
        demo_sprites[i].color = (i & 7) + 8;
    }

    word j = 0;
    for (;;) {
        byte k = j >> 4;
        for (byte i = 0; i < 16; ++i) {
            demo_sprites[i].x = 200 + sintab[(j + 8 * i) & 127] + sintab[k & 127];
            int y = 150 + sintab[(j + 8 * i + 32) & 127] + sintab[(k + 32) & 127];
            demo_sprites[i].y = y < 0 || y > 254 ? 255 : (byte)y;
        }
        show_sprites(16, 21);
        if (j == 0) sprite_phase(1, j);
        if (j == 25) sprite_phase(2, j);
        ++j;
    }
    return 0;
}
