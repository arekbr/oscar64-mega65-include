#ifndef MEGA65_CONTROLS_H
#define MEGA65_CONTROLS_H

#include <mega65/cia.h>
#include <mega65/input.h>

// Read and remove one hardware typing event. Zero means the queue was empty.
// The front byte uses the MEGA65 ASCII and extended key codes.
// The caller needs MEGA65 I/O and sole ownership of queue consumption,
// including any ROM or interrupt handler which also reads the queue.
byte controls_key_read(void);

// Current modifier state in MEGA65 I/O. See INPUT_MOD_* in input.h.
byte controls_modifiers(void);

// Return the pressed CIA_JOY_* bits, or zero when idle. Port 1 uses CIA1
// port B and port 2 uses port A, with the current hardware input routing.
// The caller must expose CIA1, keep its joystick bits as inputs, and
// coordinate keyboard-matrix scanning. These functions only read the ports.
byte controls_joystick1(void);
byte controls_joystick2(void);

#pragma compile("controls.c")

#endif
