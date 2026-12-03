#ifndef MEGA65_CIA_H
#define MEGA65_CIA_H

// CIA1 at $DC00 and CIA2 at $DD00 use the C64 layout, see c64/cia.h
// (struct CIA, cia1, cia2).  This header adds names for the bits.

#include <c64/cia.h>

// ICR ($DC0D/$DD0D).  A read returns the pending events and clears them.
// A write sets (CIA_ICR_SET) or clears the interrupt mask bits given.
#define CIA_ICR_TA				0x01
#define CIA_ICR_TB				0x02
#define CIA_ICR_ALARM			0x04
#define CIA_ICR_SP				0x08
#define CIA_ICR_FLAG			0x10
#define CIA_ICR_IR				0x80	// (R) an enabled event is pending
#define CIA_ICR_SET				0x80	// (W) set the given mask bits, else clear them

#define cia_icr_read(cia)                 ((byte)(cia).icr)
#define cia_icr_write_mask(cia, mask)     ((cia).icr = (byte)(mask))

// CRA ($DC0E/$DD0E) and CRB ($DC0F/$DD0F)
#define CIA_CR_START			0x01
#define CIA_CR_PBON				0x02
#define CIA_CR_OUTMODE			0x04
#define CIA_CR_ONESHOT			0x08
#define CIA_CR_FORCELOAD		0x10	// (W) strobe, loads the latch into the counter

// CIA1 port A ($DC00) and port B ($DC01): joystick lines, active low,
// shared with the keyboard matrix.  INPUT_CTRL_JOYSWAP in mega65/input.h
// exchanges the two ports.
#define CIA_JOY_UP				0x01
#define CIA_JOY_DOWN			0x02
#define CIA_JOY_LEFT			0x04
#define CIA_JOY_RIGHT			0x08
#define CIA_JOY_FIRE			0x10
#define CIA_JOY_MASK			0x1f

#endif
