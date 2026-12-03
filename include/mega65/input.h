#ifndef MEGA65_INPUT_H
#define MEGA65_INPUT_H

#include <c64/types.h>

// Keyboard queue, modifier state and input routing at $D610-$D612, and
// direct paddle reads at $D620-$D623 (MEGA65 personality).

// $D611 (R) modifier keys, current state
#define INPUT_MOD_LSHIFT		0x01
#define INPUT_MOD_RSHIFT		0x02
#define INPUT_MOD_CTRL			0x04
#define INPUT_MOD_MEGA			0x08
#define INPUT_MOD_ALT			0x10
#define INPUT_MOD_NOSCRL		0x20
#define INPUT_MOD_CAPS			0x40
#define INPUT_MOD_DISABLE		0x80	// disable modifiers

// $D612 input sources and joystick routing
#define INPUT_CTRL_WGTKEY		0x01	// widget board keyboard/joystick
#define INPUT_CTRL_PS2KEY		0x02	// PS/2 keyboard/joystick
#define INPUT_CTRL_PHYKEY		0x04	// physical keyboard
#define INPUT_CTRL_VRTKEY		0x08	// virtual keyboard
#define INPUT_CTRL_PS2JOY		0x10	// keyboard simulated joystick
#define INPUT_CTRL_JOYSWAP		0x20	// exchange joystick ports 1 and 2
#define INPUT_CTRL_LJOYA		0x40	// rotate joystick A by 180 degrees
#define INPUT_CTRL_LJOYB		0x80	// rotate joystick B by 180 degrees

struct M65Input
{
	volatile byte	ascii_key;		// $D610 (R) front of the typing queue, 0 = empty, (W) removes it
	volatile byte	modifiers;		// $D611 INPUT_MOD_*
	volatile byte	ctrl;			// $D612 INPUT_CTRL_*
};

struct M65Paddles
{
	volatile byte	port_a_x;		// $D620 (R)
	volatile byte	port_a_y;		// $D621 (R)
	volatile byte	port_b_x;		// $D622 (R)
	volatile byte	port_b_y;		// $D623 (R)
};

#define m65_input	(*((struct M65Input *)0xd610))
#define m65_paddles	(*((struct M65Paddles *)0xd620))

// Front of the hardware typing queue as ASCII, 0 when the queue is empty.
// Reading does not remove the key.
inline byte input_key_peek(void);

// Remove the front key from the queue (write to $D610).
inline void input_key_pop(void);

#pragma compile("input.c")

#endif
