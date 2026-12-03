#include <mega65/audio.h>
#include <mega65/controls.h>
#include <mega65/io.h>
#include <mega65/vic4.h>
#include <stdio.h>

int main(void)
{
	puts("1-4 PLAY  SPACE STOPS  ESC EXITS");
	puts("MOVE EITHER JOYSTICK TO CHANGE THE BORDER");

	// Own the hardware typing queue and joystick matrix during the demo.
	__asm {
		php
		sei
	}
	io_select_mega65();
	byte old_ddra = cia1.ddra;
	byte old_ddrb = cia1.ddrb;
	byte old_border = vic4.color_border;
	cia1.ddra = 0;
	cia1.ddrb = 0;
	while (controls_key_read())
		;

	byte chip = 0;
	for (;;)
	{
		byte key = controls_key_read();
		if (key == 0x1b)
			break;
		if (key == 0x20 && chip)
		{
			audio_sid_stop(chip);
			chip = 0;
		}
		if (key >= 0x31 && key <= 0x34)
		{
			if (chip)
				audio_sid_stop(chip);
			chip = key - 0x30;
			audio_sid_play(chip, 0x1800 + (word)chip * 0x0200);
		}

		byte port1 = controls_joystick1();
		byte port2 = controls_joystick2();
		vic4.color_border = port1 ? 2 : port2 ? 5 : old_border;
	}
	if (chip)
		audio_sid_stop(chip);
	vic4.color_border = old_border;
	cia1.ddra = old_ddra;
	cia1.ddrb = old_ddrb;
	__asm {
		plp
	}
	return 0;
}
