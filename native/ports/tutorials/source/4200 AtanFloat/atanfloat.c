#include "native.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Image for cross hair sprite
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

// Center of screen in cross hair sprite coordinates
static const int CenterX = 160 + 24 - 7;
static const int CenterY = 100 + 50 - 7;

int main(void)
{
	lesson_console_sprites();
	// Init sprites
	memcpy(Sprite, SpriteImage, 64);

	lesson_sprite_set(0, true, CenterX, CenterY, (unsigned)Sprite / 64, LESSON_WHITE, false, false, false);
	lesson_sprite_set(1, true, CenterX, CenterY, (unsigned)Sprite / 64, LESSON_BLACK, false, false, false);

	// Relative sprite position
	int sx = 0, sy = 0;
	for(;;)
	{
		// Move sprite with joystick
		struct LessonJoystick joystick = lesson_joystick();
		sx += joystick.x;
		sy += joystick.y;
		m65_sprite_move(0, CenterX + sx, CenterY + sy);

		// Calculate inverse tangens of sprite position, use border color
		// to show raster time used
		vic4.color_border++;
		float a = atan2(sy, sx);
		vic4.color_border--;

		// Print result
		printf("%4d, %4d, %5.3f\n", sx, sy, a);

		// Wait for next frame
		m65_raster_wait_frame();
	}

	return 0;
}
