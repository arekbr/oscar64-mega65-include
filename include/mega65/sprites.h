#ifndef MEGA65_SPRITES_H
#define MEGA65_SPRITES_H

#include <c64/types.h>

#define M65_SPRITE_MULTICOLOR 0x01
#define M65_SPRITE_EXPAND_X   0x02
#define M65_SPRITE_EXPAND_Y   0x04

// Hide all sprites and select 24x21 objects in H320/V200 coordinates.
// The caller owns the sprite registers and installs its pointer table.
// This also clears the VIC-IV extended IRQ enable in $D07A.
void m65_sprite_standard(void);

// Move one legacy-coordinate sprite with VIC-IV I/O visible. The caller
// owns position and the shared high-X register. Y is the one-byte position;
// select a V200 sprite and clear its extended-Y bits for VIC-II coordinates.
bool m65_sprite_move(byte sprite, word x, byte y);

// Set the position, color and flags of a standard sprite. The caller sets
// the image pointer and calls m65_sprite_show to make the object visible.
bool m65_sprite_configure(byte sprite, word x, byte y, byte color, byte flags);
bool m65_sprite_show(byte sprite, bool enabled);

#pragma compile("sprites.c")
#endif
