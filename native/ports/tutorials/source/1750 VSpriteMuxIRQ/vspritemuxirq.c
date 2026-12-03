#include "mux.h"
#include <string.h>
#include <oscar.h>
#include <math.h>

// Sprite image resource
const char SpriteImage[] = {
	#embed spd_sprites  lzo "../Resources/numballs.spd"
};

// Screen memory
char * const Screen = (char *)0xc000;

char * const Font = (char *)LESSON_FONT;

char * const Sprite = (char *)LESSON_SPRITE_RAM;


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
	for(int i=0; i<24; i++)
	{
		lesson_mux_sprite(i, 0, 0, i, (i & 7) + 8);
	}

	// Enable multi color mode
	vic4.spr_multi = 0xff;

	int spx[24], spy[24];

	unsigned j = 0;
	for(;;)
	{
		// take a long time to calculate sprite position
		for(char i=0; i<24; i++)
		{
			spx[i] = 172 + int(100 * cos((j + 4 * i) * (PI / 48)));
			spy[i] = 140 + int(100 * sin((j + 4 * i) * (PI / 48)));
		}
		j++;

		// now wait for a safe spot to update the sprites
		vic4.color_border = LESSON_YELLOW;
		lesson_wait_line(50);
		vic4.color_border = LESSON_BLUE;

		// update the sprites
		for(char i=0; i<24; i++)
			lesson_mux_position(i, spx[i], spy[i]);

		vic4.color_border = LESSON_BLACK;
		lesson_mux_display(24, true);
	}

	return 0;
}
