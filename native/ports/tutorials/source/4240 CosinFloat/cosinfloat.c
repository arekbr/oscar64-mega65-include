#include "native.h"
#include <math.h>
#include <string.h>

static const char SpriteImage[64] = {
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x00, 0x00, 0x00,
	0xfc, 0x7e, 0x00,
	0x00, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,
	0x01, 0x00, 0x00,	
};

char * const Sprite = (char *)LESSON_SPRITE_RAM;

static const int CenterX = 160 + 24 - 7;
static const int CenterY = 100 + 50 - 7;


int main(void)
{
	lesson_sprites();
	// Init sprites
	memcpy(Sprite, SpriteImage, 64);

	lesson_sprite_set(0, true, CenterX, CenterY, (unsigned)Sprite / 64, LESSON_WHITE, false, false, false);
	lesson_sprite_set(1, true, CenterX, CenterY, (unsigned)Sprite / 64, LESSON_BLACK, false, false, false);

	// Eight bit angle
	char w = 0;
	for(;;)
	{
		// Calculate position on circle using sin and cos float operations
		vic4.color_border++;
		int sx = 64 * cos(w * PI / 128.0);
		int sy = 64 * sin(w * PI / 128.0);
		vic4.color_border--;

		// Move sprite
		m65_sprite_move(0, CenterX + sx, CenterY + sy);

		// Advance
		w++;


		m65_raster_wait_frame();
	}

	return 0;

}