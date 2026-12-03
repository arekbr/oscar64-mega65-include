#include "native.h"

// Prepare a secion for the SID file
#pragma section( music, 0)

// The SID file is exported for the 0xa000..0xc000 region
#pragma region( music, 0xa000, 0xc000, , , {music} )

// Set the data segment to be the newly created music section,
// so all initialized data gets placed there by the linker
#pragma data(music)

// Make sure that the music data is not dropped by the linker for
// not being referenced with the "__export" storage qualifier.
// We also drop the first 0x7e bytes of the SID file, they contain
// only file level meta data
__export const char music[] = {
	#embed 0x2000 0x7e "../Resources/gtu_a000_1x.sid" 
};

// Restore the data segment to use the default data section again
#pragma data(data)


// Initialize the music playback for the given sub tune
void music_init(char tune)
{
	// Call the function entry using inline assembler
	__asm
	{
		lda		tune
		jsr		$a000
	}
}

// Iterate the music playback routine, must be called onece
// per video frame
void music_play(void)
{
	// Call the function entry using inline assembler
	__asm
	{
		jsr		$a003
	}
}

__hwinterrupt void music_irq(void)
{
	m65_raster_irq_ack();
	vic4.color_border++;
	music_play();
	vic4.color_border--;
}

int main(void)
{
	// Map in the RAM underneath the BASIC rom
	m65_take_machine();
	vic4.ctrl_c |= VIC4_CTRLC_VFAST;

	// Run the original SID player from a native raster IRQ.
	music_init(0);
	m65_irq_vector_write((word)music_irq);
	m65_raster_irq_arm(250);
	__asm { cli }

	// Keep writing to the VIC-IV screen while the IRQ plays the tune.
	lesson_text(LESSON_SCREEN, LESSON_ROM_FONT, false);
	memset((byte *)LESSON_COLOR, 1, 1000);
	static const char message[] = S"HELLO WORLD ";
	for (;;)
		for (word i = 0; i < 1000; ++i)
			((volatile char *)LESSON_SCREEN)[i] = message[i % (sizeof(message) - 1)];
	return 0;
}
