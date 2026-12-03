#ifndef MEGA65_SID_H
#define MEGA65_SID_H

// The MEGA65 has four SIDs using the C64 register layout (struct SID in
// c64/sid.h). The comments give the core’s default channel assignments.

#include <c64/sid.h>

#define sid1	(*((struct SID *)0xd400))	// right
#define sid2	(*((struct SID *)0xd420))	// right
#define sid3	(*((struct SID *)0xd440))	// left
#define sid4	(*((struct SID *)0xd460))	// left

// $D63C SID mode (MEGA65 personality)
#define SID_MODE_MASK			0x0f	// 0 = 6581, 1 = 8580, per SID
#define SID_MODE_EXTRA_ENABLE	0x10	// extra SID registers
#define SID_MODE_RESETSRC_MASK	0xe0	// (R) source of the last CPU reset

#define sid_mode	(*((volatile byte *)0xd63c))

#endif
