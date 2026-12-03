#ifndef MEGA65_SPRITE_MUX_DEMO_H
#define MEGA65_SPRITE_MUX_DEMO_H

#include "sprite_demo.h"
#include <mega65/sprite_mux.h>

static struct M65SpriteMuxFrame demo_frames[2];
static struct M65VirtualSprite demo_sprites[M65_SPRITE_MUX_MAX];
static byte demo_active;
static bool demo_started;

static void show_sprites(byte count, byte height)
{
    struct M65SpriteMuxFrame *frame = demo_frames + (demo_active ^ 1);
    if (!m65_sprite_mux_build(frame, DEMO_POINTERS, demo_sprites, count, height))
        return;

    if (demo_started) {
        __asm volatile { php
            sei
        }
        byte previous = m65_raster_schedule_frame();
        bool queued = m65_raster_schedule_queue(frame->events, frame->count);
        __asm volatile { plp }
        if (!queued)
            return;
        while (m65_raster_schedule_frame() == previous) {}
    } else {
        if (!m65_raster_schedule_start(frame->events, frame->count))
            return;
        demo_started = true;
        __asm { cli }
    }
    demo_active ^= 1;
}

static void sprite_phase(byte checkpoint, word animation)
{
#ifdef M65_SPRITE_TEST
    volatile byte *result = (volatile byte *)0x1600;
    byte frame = m65_raster_schedule_frame();
    while ((byte)(m65_raster_schedule_frame() - frame) < 2) {}
    result[1] = demo_frames[demo_active].assigned;
    result[3] = (byte)animation;
    result[4] = animation >> 8;
    result[2] = 0;
    result[0] = checkpoint;
    while (!result[2]) {}
    result[2] = 0;
#endif
}

#endif
