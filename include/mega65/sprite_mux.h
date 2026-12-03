#ifndef MEGA65_SPRITE_MUX_H
#define MEGA65_SPRITE_MUX_H

#include "raster_schedule.h"

#define M65_SPRITE_MUX_MAX 64

struct M65VirtualSprite
{
    word x;
    word image; // 64-byte unit of a physical Chip RAM address
    byte y;
    byte color;
};

struct M65SpriteMuxFrame
{
    struct M65RasterEvent events[M65_SPRITE_MUX_MAX];
    struct M65RasterWrite writes[6 * M65_SPRITE_MUX_MAX + 2];
    byte count;
    byte assigned;
};

// Build one VIC-IV sprite frame for the native raster scheduler. Select a
// CPU-visible 16-bit pointer table and standard logical raster timing.
// The caller owns all eight slots and configures a common V200 height
// (21 lines normally, 42 with Y expansion), SPRYADJ=0 and SPR640 clear.
// The image pointers must name 64-byte-aligned Chip RAM images.
// Sprites are sorted stably by Y. Sprites that would exceed eight concurrent
// slots are skipped; assigned reports how many fit. Entries with Y=$FF are off.
// Keep the frame and table mapped and leave submitted frame data immutable
// until the raster scheduler adopts a replacement. No MMIO is touched here.
bool m65_sprite_mux_build(struct M65SpriteMuxFrame *frame, volatile byte *table,
                         const struct M65VirtualSprite *sprites, byte count,
                         byte height);

#pragma compile("sprite_mux.c")

#endif
