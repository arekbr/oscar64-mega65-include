#ifndef MEGA65_IO_H
#define MEGA65_IO_H

#include <c64/types.h>

// I/O personality key at $D02F (VIC-IV:KEY, VIC-III:KEY, ETH:KEY, VIC-II:KEY).
// The personality is selected by writing two key bytes in sequence.  A write
// outside the unlock sequences selects the C64 personality.

#define IO_KEY_ADDR		0xd02f

#define IO_KEY_MEGA65_1	0x47
#define IO_KEY_MEGA65_2	0x53
#define IO_KEY_C65_1	0xa5
#define IO_KEY_C65_2	0x96
#define IO_KEY_ETH_1	0x45
#define IO_KEY_ETH_2	0x54
#define IO_KEY_C64		0x00

#define io_key	(*((volatile byte *)IO_KEY_ADDR))

// Select the MEGA65 (VIC-IV) I/O personality: writes $47, $53 to $D02F.
inline void io_select_mega65(void);

// Select the C65 (VIC-III) I/O personality: writes $A5, $96 to $D02F.
inline void io_select_c65(void);

// Select the C64 (VIC-II) I/O personality: writes $00, $00 to $D02F.
inline void io_select_c64(void);

#pragma compile("io.c")

#endif
