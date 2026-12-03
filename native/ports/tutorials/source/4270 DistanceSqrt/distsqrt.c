#include "native.h"
#include <stdio.h>
#include <string.h>
#include <fixmath.h>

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
	lesson_console_sprites();
	// Init sprites
	memcpy(Sprite, SpriteImage, 64);

	lesson_sprite_set(0, true, CenterX, CenterY, (unsigned)Sprite / 64, LESSON_WHITE, false, false, false);
	lesson_sprite_set(1, true, CenterX, CenterY, (unsigned)Sprite / 64, LESSON_BLACK, false, false, false);

	// Sprite coordinates
	int sx = 0, sy = 0;
	for(;;)
	{
		// Move sprite with joystick
		struct LessonJoystick joystick = lesson_joystick();
		sx += joystick.x;
		sy += joystick.y;
		m65_sprite_move(0, CenterX + sx, CenterY + sy);

		// Calculate distance from center using integer square root
		vic4.color_border++;
		int d = usqrt(sx * sx + sy * sy);
		vic4.color_border--;

		// Print result
		printf("%4d, %4d, %4d\n", sx, sy, d);

		m65_raster_wait_frame();
	}

	return 0;
}
