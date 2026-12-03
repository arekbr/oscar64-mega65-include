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
0, 4, 9, 13, 18, 22, 26, 30, 34, 38, 42, 46, 50, 54, 57, 60, 64, 67, 70, 72, 75, 77, 79, 81, 83, 85, 86, 87, 88, 89, 90, 90, 90, 90, 90, 89, 88, 87, 86, 85, 83, 81, 79, 77, 75, 72, 70, 67, 64, 60, 57, 54, 50, 46, 42, 38, 34, 30, 26, 22, 18, 13, 9, 4, 0, -4, -9, -13, -18, -22, -26, -30, -34, -38, -42, -46, -50, -54, -57, -60, -64, -67, -70, -72, -75, -77, -79, -81, -83, -85, -86, -87, -88, -89, -90, -90, -90, -90, -90, -89, -88, -87, -86, -85, -83, -81, -79, -77, -75, -72, -70, -67, -64, -60, -57, -54, -50, -46, -42, -38, -34, -30, -26, -22, -18, -13, -9, -4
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
	for(int i=0; i<32; i++)
	{
		lesson_mux_sprite(i, 0, 0, i, (i & 7) + 8);
	}

	// Enable multi color mode
	vic4.spr_multi = 0xff;

	unsigned j = 0;
	for(;;)
	{
		// move sprites around
		for(char i=0; i<32; i++)
			lesson_mux_position(i, 172 + sintab[(j + 4 * i) & 127], 140 + sintab[(j + 4 * i + 32) & 127]);

		j++;
		lesson_mux_display(32, false);

	}

	return 0;
}
