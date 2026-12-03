#ifndef MEGA65_BITMAP_H
#define MEGA65_BITMAP_H

#include "video.h"

// Configure VIC-IV's 320x200 one-bit or 160x200 two-bit bitmap fetch.
// The bitmap has 8000 bytes in 40x25 cells of eight raster bytes each.
// Screen RAM holds 1000 color-pair bytes and Color RAM contributes
// the fourth color in multicolor mode.
//
// Addresses are physical Chip RAM. The bitmap must be 8 KiB aligned.
// Set up standard V200 timing, borders, and text origin first. Call
// with MEGA65 I/O visible and exclusive ownership of the display and
// legacy raster compare. Leaves HOTREG off and sets compare bit 8 to 0.
bool video_bitmap_set(unsigned long screen, unsigned long bitmap,
                      word color_offset, bool multicolor);

#pragma compile("bitmap.c")

#endif
