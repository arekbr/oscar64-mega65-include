#ifndef MEGA65_SAMPLE_GAME_CHARWIN_H
#define MEGA65_SAMPLE_GAME_CHARWIN_H

// Keep Oscar64's 40-column drawing routines. The native game adapter
// selects a 40-byte pitch and Color RAM offset 0, visible at CPU $D800.
// CharWin only reads and writes those two buffers and has no VIC/IRQ calls.
#include <c64/charwin.h>

#endif
