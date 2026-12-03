#include "native.h"
#include <string.h>
#include <oscar.h>

// Four sprite images with the animation frames of
// a rotating beach ball, data is stored in a .spd file
// Sprite data is lz compressed by the compiler

const char SpriteImage[] = {
	#embed spd_sprites  lzo "../Resources/beachball.spd"
};

// Screen memory

// Sprite memory, unused if our program is not too large
char * const Sprite = (char *)LESSON_SPRITE_RAM;


int main(void)
{
	lesson_sprites();
	// Expand sprite image into VIC available area
	oscar_expand_lzo(Sprite, SpriteImage);

	// Initialize sprite data structures

	// Set sprites on screen
	for(char i=0; i<8; i++)
		lesson_sprite_set(i, true, 30 + 20 * i, 60 + 20 * i, (unsigned)Sprite / 64, i + 7, false, false, false);

	char y = 0;
	while (true)
	{
		// For all sprites
		for(char i=0; i<8; i++)
		{
			// Move them into new position
			m65_sprite_move(i, 30 + 20 * i, 60 + 20 * i + y);
			
			// Advance animation frame every four video frames, 
			// animation has a cycle of four
			// Each sprite has a different starting frame
			char frame = ((y >> 2) + i) & 3;

			// Set mew animation frame
			lesson_sprite_image(i, (unsigned)Sprite / 64 + frame);
		}

		// Move sprites down
		y++;

		// Wait for next video frame
		m65_raster_wait_frame();
	}

	return 0;
}
