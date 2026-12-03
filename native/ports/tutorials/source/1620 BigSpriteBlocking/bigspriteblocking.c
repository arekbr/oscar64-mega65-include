#include "native.h"
#include <string.h>
#include <stdlib.h>

static char * const Screen	=	(char *)LESSON_SCREEN;
static char * const Color	=	(char *)LESSON_COLOR; 
static char * const Sprites =	(char *)LESSON_SPRITE_RAM;

// Sprite data for a a 24x21 square sprite
static const char spimage[63] = {
	0b11111111, 0b11111111, 0b11111111,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b10000000, 0b00000000, 0b00000001,
	0b11111111, 0b11111111, 0b11111111
};

void display_init(void)
{
	memcpy(Sprites, spimage, 64);
	memset(Screen, 32, 1000);
	memset(Color, LESSON_LT_BLUE, 1000);	
}

void char_put(char x, char y, char ch, char color)
{
	Screen[40 * y + x] = ch;
	Color[40 * y + x] = color;
}

char char_get(char x, char y)
{
	return Screen[40 * y + x];
}

// Get character at given screen position in pixel
char char_get_pix(int x, int y)
{
	return Screen[40 * (y >> 3) + (x >> 3)];
}

// Check if a horizontal line is blocked
bool spr_is_blocked_h(int x, int y)
{
	return 
		char_get_pix(x,      y) >= 128 ||
		char_get_pix(x +  8, y) >= 128 ||
		char_get_pix(x + 16, y) >= 128 ||
		char_get_pix(x + 23, y) >= 128;
}

// Check if a vertical line is blocked
bool spr_is_blocked_v(int x, int y)
{
	return 
		char_get_pix(x, y     ) >= 128 ||
		char_get_pix(x, y + 8 ) >= 128 ||
		char_get_pix(x, y + 16) >= 128 ||
		char_get_pix(x, y + 20) >= 128;
}


int main(void)
{
	lesson_sprites();
	display_init();

	int spx = 142, spy = 90;

	lesson_sprite_set(0, true, spx + 24, spy + 50, (unsigned)Sprites / 64, LESSON_WHITE, false, false, false);

	for(char i=0; i<50; i++)
	{
		char_put(rand() % 40, rand() % 25, 160, LESSON_LT_BLUE);
	}

	for(;;)
	{
		struct LessonJoystick joystick = lesson_joystick();

		// Move left or right if not colliding
		if (joystick.x < 0 && spx > 0 && !spr_is_blocked_v(spx - 1, spy))
			spx--;
		else if (joystick.x > 0 && spx < 296 && !spr_is_blocked_v(spx + 24, spy))
			spx++;

		// Move up or down if not colliding
		if (joystick.y < 0 && spy > 0 && !spr_is_blocked_h(spx, spy - 1))
			spy--;
		else if (joystick.y > 0 && spy < 179 && !spr_is_blocked_h(spx, spy + 21))
			spy++;

		m65_sprite_move(0, spx + 24, spy + 50);
		m65_raster_wait_frame();
	}

	return 0;
}
