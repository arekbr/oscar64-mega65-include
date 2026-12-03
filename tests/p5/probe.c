#include <mega65/audio.h>
#include <mega65/controls.h>
#include <mega65/io.h>

#define PROBE ((volatile byte *)0x1600)

int main(void)
{
	// BASIC RUN enters the probe normally. The test owns input until reset.
	__asm {
		sei
		cld
	}
	io_select_mega65();
	cia1.ddra = 0;
	cia1.ddrb = 0;
	while (controls_key_read())
		;

	PROBE[1] = 0; // command from the test, cleared after the result is written
	PROBE[0] = 0x5a;
	for (;;)
	{
		switch (PROBE[1])
		{
		case 1:
			PROBE[8] = input_key_peek();
			PROBE[9] = input_key_peek();
			PROBE[10] = controls_key_read();
			PROBE[11] = input_key_peek();
			input_key_pop();
			PROBE[12] = controls_key_read();
			PROBE[13] = input_key_peek();
			break;
		case 2:
			PROBE[8] = controls_modifiers();
			PROBE[9] = controls_key_read();
			PROBE[10] = controls_key_read();
			PROBE[11] = controls_key_read();
			break;
		case 3:
			PROBE[8] = controls_joystick1();
			PROBE[9] = controls_joystick2();
			break;
		case 4:
			PROBE[8] = audio_sid_play(PROBE[2], (word)PROBE[3] | (word)PROBE[4] << 8);
			break;
		case 5:
			PROBE[8] = audio_sid_stop(PROBE[2]);
			break;
		default:
			continue;
		}
		PROBE[1] = 0;
	}
}
