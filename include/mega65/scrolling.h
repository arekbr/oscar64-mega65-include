#ifndef MEGA65_SCROLLING_H
#define MEGA65_SCROLLING_H

#include <c64/types.h>

// Configure fixed clipping in physical pixels and raster lines with
// VIC-IV I/O visible.
// The caller owns display timing and keeps the selected viewport inside
// the active mode. This disables HOTREG and preserves RSTDEL and the
// non-position bits in the border registers. Changes are immediate.
bool m65_scroll_window(word side, word top, word bottom);

// Change just one physical text origin in the selected VIC-IV layout,
// with VIC-IV I/O visible.
// Call while HOTREG is off, with exclusive access to that origin register.
// Apply the move in blanking or via a raster IRQ for an intentional split.
// A value above $fff is rejected before changing registers.
bool m65_scroll_x(word x);
bool m65_scroll_y(word y);

#pragma compile("scrolling.c")
#endif
