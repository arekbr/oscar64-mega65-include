#include "controls.h"

byte controls_key_read(void)
{
	byte key = input_key_peek();
	if (key)
		input_key_pop();
	return key;
}

byte controls_modifiers(void)
{
	return m65_input.modifiers;
}

byte controls_joystick1(void)
{
	return (byte)~cia1.prb & CIA_JOY_MASK;
}

byte controls_joystick2(void)
{
	return (byte)~cia1.pra & CIA_JOY_MASK;
}
