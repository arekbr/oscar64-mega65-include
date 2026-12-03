#define LESSON_SPRITE_TABLE 0xa800
#include "raster.h"
#include <string.h>
#include <oscar.h>


const char SpriteImage[] = {
	#embed spd_sprites  lzo "../Resources/numballs.spd"
};

// Screen memory
char * const Screen = (char *)0xc000;

char * const Font = (char *)LESSON_FONT;

char * const Sprite = (char *)LESSON_SPRITE_RAM;

static const char sintab[] = 
	{10, 12, 14, 16, 17, 18, 19, 20, 20, 20, 19, 18, 17, 16, 14, 12, 10, 8, 6, 4, 3, 2, 1, 0, 0, 0, 1, 2, 3, 4, 6, 8};
	

struct LessonRasterCode	*	rirq_bands[4];

int main(void)
{
	lesson_sprites();
	// Ensure bank safety


	// Copy char ROM into RAM

	dma_memory_copy_rom((word)Font, LESSON_ROM_FONT, 2048);

	// Expand sprite images

	oscar_expand_lzo(Sprite, SpriteImage);


	// Init sprite system

	// Move VIC into bank 0xc000 to 0xffff
	lesson_text((word)Screen, (word)Font, false);

	// Clear screen
	memset(Screen, ' ', 1000);

	// Setup colors
	vic4.color_border = LESSON_MED_GREY;
	vic4.color_back = LESSON_MED_GREY;
	vic4.spr_mcolor0 = LESSON_BLACK;
	vic4.spr_mcolor1 = LESSON_WHITE;

	// Init sprites
	for(int i=0; i<8; i++)
		lesson_sprite_set(i, true, 24 + 36 * i, 50, LESSON_SPRITE_RAM / 64 + i, LESSON_PURPLE, true, false, false);

	// Init the raster IRQ system to use the kernal iterrupt vector


	// We use four bands
	char ypos[4];

	for(char i=0; i<4; i++)
	{
		// Start position of the band in raster lines
		ypos[i] = 50 + 50 * i;

		// Build raster interrupt code for sprite band
		rirq_bands[i] = lesson_raster_alloc(16 + 2);

		// Change background color to indicate band start
		lesson_raster_write(rirq_bands[i], 0, &vic4.color_back, LESSON_GREEN + i);
		lesson_raster_write(rirq_bands[i], 1, &vic4.color_border, LESSON_GREEN + i);

		// Change vertical position and image for all eight sprites
		for(char j=0; j<8; j++)
		{
			lesson_raster_write(rirq_bands[i], j +  2, &vic4.spr_pos[j].y, ypos[i]);
			lesson_raster_write(rirq_bands[i], j + 10, (volatile byte *)LESSON_SPRITE_TABLE + 2 * j, (byte)(LESSON_SPRITE_RAM / 64 + 8 * i + j));
		}

		// Put the raster interrupt code at raster slightly above the sprite position
		lesson_raster_set(i, ypos[i] - 5, rirq_bands[i]);
	}

	// Prepare the raster IRQ order
	lesson_raster_sort();

	// start raster IRQ processing
	lesson_raster_start();

	// Do some animation
	char t = 0;
	for(;;)
	{		
		// Wait one frame
		m65_raster_wait_frame();

		// Modify y position of sprites using a sine table
		for(char i=0; i<4; i++)
			for(char j=0; j<8; j++)
				lesson_raster_data(rirq_bands[i], j + 2, ypos[i] + sintab[(t + 8 * i + 4 * j) & 31]);

		// Next frame
		t++;
	}

	return 0;
}
