#ifndef MEGA65_TUTORIAL_MUX_H
#define MEGA65_TUTORIAL_MUX_H

#define LESSON_SPRITE_TABLE 0xa800
#include "native.h"
#include <mega65/sprite_mux.h>

static struct M65SpriteMuxFrame lesson_mux_frames[2];
static struct M65VirtualSprite lesson_mux_sprites[32];
static byte lesson_mux_active;
static bool lesson_mux_started;

static void lesson_mux_position(byte sprite, word x, byte y)
{
    lesson_mux_sprites[sprite].x = x;
    lesson_mux_sprites[sprite].y = y;
}

static void lesson_mux_sprite(byte sprite, word x, byte y, byte image, byte color)
{
    lesson_mux_position(sprite, x, y);
    lesson_mux_sprites[sprite].image = LESSON_SPRITE_RAM / 64 + image;
    lesson_mux_sprites[sprite].color = color;
}

static void lesson_mux_display(byte count, bool vblank)
{
    struct M65SpriteMuxFrame *frame = &lesson_mux_frames[lesson_mux_active ^ 1];
    if (!m65_sprite_mux_build(frame, (volatile byte *)LESSON_SPRITE_TABLE, lesson_mux_sprites, count, 21))
        lesson_hold();
    if (vblank && frame->events[frame->count - 1].line < 250)
    {
        struct M65RasterEvent *event = frame->events + frame->count++;
        event->line = 250;
        event->writes = 0;
        event->count = 0;
    }

    if (!lesson_mux_started)
    {
        if (!m65_raster_schedule_start(frame->events, frame->count))
            lesson_hold();
        lesson_mux_started = true;
        __asm { cli }
    }
    else
    {
        __asm volatile { php
            sei }
        byte previous = m65_raster_schedule_frame();
        bool queued = m65_raster_schedule_queue(frame->events, frame->count);
        __asm volatile { plp }
        if (!queued)
            lesson_hold();
        while (previous == m65_raster_schedule_frame())
            ;
    }
    lesson_mux_active ^= 1;
}

#endif
