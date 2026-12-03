#include "mux.h"
#include <string.h>
#include <oscar.h>

// Sprite image resource
const char SpriteImage[] = {
	#embed spd_sprites  lzo "../Resources/numballs.spd"
};

// Screen memory
char * const Screen = (char *)0xc000;

char * const Font = (char *)LESSON_FONT;

char * const Sprite = (char *)LESSON_SPRITE_RAM;

static const signed char sintab[] = {
0, 3, 7, 10, 14, 17, 20, 24, 27, 30, 33, 36, 39, 42, 44, 47, 49, 52, 54, 56, 58, 60, 62, 63, 65, 66, 67, 68, 69, 69, 70, 70, 70, 70, 70, 69, 69, 68, 67, 66, 65, 63, 62, 60, 58, 56, 54, 52, 49, 47, 44, 42, 39, 36, 33, 30, 27, 24, 20, 17, 14, 10, 7, 3, 0, -3, -7, -10, -14, -17, -20, -24, -27, -30, -33, -36, -39, -42, -44, -47, -49, -52, -54, -56, -58, -60, -62, -63, -65, -66, -67, -68, -69, -69, -70, -70, -70, -70, -70, -69, -69, -68, -67, -66, -65, -63, -62, -60, -58, -56, -54, -52, -49, -47, -44, -42, -39, -36, -33, -30, -27, -24, -20, -17, -14, -10, -7, -3
};

int main(void)
{
	lesson_sprites();

	// Copy char ROM into RAM

	dma_memory_copy_rom((word)Font, LESSON_ROM_FONT, 2048);

	// Expand sprite images

	oscar_expand_lzo(Sprite, SpriteImage);


	// Move VIC into bank 0xc000 to 0xffff
	lesson_text((word)Screen, (word)Font, false);

	// Clear screen
	memset(Screen, ' ', 1000);

	// Setup colors
	vic4.color_border = LESSON_MED_GREY;
	vic4.color_back = LESSON_MED_GREY;
	vic4.spr_mcolor0 = LESSON_BLACK;
	vic4.spr_mcolor1 = LESSON_WHITE;

	// initialize sprites
	for(int i=0; i<16; i++)
	{
		lesson_mux_sprite(i, 0, 0, i, (i & 7) + 8);
	}

	vic4.spr_multi = 0xff;

	unsigned j = 0;
	for(;;)
	{
		// move sprites around
		for(char i=0; i<16; i++)
			lesson_mux_position(i, 172 + sintab[(j + 8 * i) & 127], 140 + sintab[(j + 8 * i + 32) & 127]);

		j++;
		lesson_mux_display(16, false);

	}

	return 0;
}