#include "sprite_mux_demo.h"

static const char charset[32 * 8] = {
	#embed "scifiglyph.bin"	
};


static const char * const scrolltext[] = {


"This sample uses",
"six sprites",
"multiplexed six",
"times to provide",
"twelve lines of",
"text with eighteen",
"characters each",
"",
"each character is",
"extracted from a",
"custom font into a",
"new sprite and the",
"sprites are then",
"moved up the",
"screen",
"",
"interrupts are",
"used to switch the",
"sprite vertical",
"position and",
"graphics",
"data every two",
"character lines"
"",
"",
"",
"",
""
};


#define LINE_COUNT (sizeof(scrolltext) / sizeof(scrolltext[0]))
#define BANDS ((LINE_COUNT + 1) / 2)

static char spriteset[BANDS * 6 * 64];
#pragma align(spriteset, 64)

// Expand a line of source text into buffer centered

static void readline(char * dp, byte n)
{
	const char * sp = scrolltext[n];

	// Count number of characters

	char s = 0;
	while (s < 18 && sp[s])
		s++;
	
	// Left padding

	char l = (18 - s) >> 1;
	char i = 0;
	while (i < l)
		dp[i++] = ' ';

	// Text in center
	s = 0;
	while (i < 18 && sp[s])
		dp[i++] = sp[s++];

	// Right padding
	while (i < 18)
		dp[i++] = ' ';
}

// Expand six characters into sprite

static void expandline(const char * line, byte sppos, byte ty)
{
	// Target position for first character
	char	*	dp = spriteset + 64 * sppos + 3 * ty;


	char	xl = 0;
	for(char x=0; x<6; x++)
	{
		// Source character data
		const char * sp = charset + 8 * (line[x] & 0x1f);

		// Copy eight rows
		dp[ 0] = sp[0];	dp[ 3] = sp[1];	dp[ 6] = sp[2];	dp[ 9] = sp[3];
		dp[12] = sp[4];	dp[15] = sp[5];	dp[18] = sp[6];	dp[21] = sp[7];

		// Next character
		dp++;
		xl++;

		// Advance to next sprite
		if (xl == 3)
		{
			dp += 61;
			xl = 0;
		}
	}
}

static void build_text(void)
{
    char line[18];
    for (byte index = 0; index < LINE_COUNT; ++index) {
        readline(line, index);
        byte image = (index / 2) * 6;
        byte y = index & 1 ? 12 : 0;
        for (byte part = 0; part < 3; ++part)
            expandline(line + 6 * part, image + 2 * part, y);
    }
}

int main(void)
{
    sprite_demo_init(0, 0, 255);
    build_text();
    word image = (word)spriteset / 64;
    byte offset = 0;
    byte top = 0;
    word step = 0;
    for (;;) {
        byte band = top;
        for (byte row = 0; row < 6; ++row) {
            word y = offset + 48 * row;
            for (byte i = 0; i < 6; ++i) {
                struct M65VirtualSprite *sprite = demo_sprites + row * 6 + i;
                sprite->x = 40 + 48 * i;
                sprite->y = y < 255 ? (byte)y : 255;
                sprite->image = image + 6 * band + i;
                sprite->color = 1;
            }
            if (++band == BANDS)
                band = 0;
        }
        show_sprites(36, 42);
        if (step == 0) sprite_phase(1, step);
        if (step == 7) sprite_phase(2, step);
        ++step;
        if (offset) {
            --offset;
        } else {
            offset = 47;
            if (++top == BANDS)
                top = 0;
        }
    }
    return 0;
}
