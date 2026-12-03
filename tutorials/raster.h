#ifndef MEGA65_TUTORIAL_RASTER_H
#define MEGA65_TUTORIAL_RASTER_H

#include "native.h"
#include <stdlib.h>

#define LESSON_RASTER_OPERATIONS 20
#define LESSON_RASTER_EVENTS 16

struct LessonRasterCode
{
    struct M65LessonWrite
    {
        volatile byte *address;
        volatile byte value;
    } write[LESSON_RASTER_OPERATIONS];
    byte count;
};

static struct LessonRasterCode *lesson_raster_code[LESSON_RASTER_EVENTS];
static byte lesson_raster_line[LESSON_RASTER_EVENTS];
static byte lesson_raster_order[LESSON_RASTER_EVENTS];
static byte lesson_raster_count, lesson_raster_next;
static volatile byte lesson_raster_frames;

static void lesson_raster_build(struct LessonRasterCode *code, byte count)
{
    memset(code, 0, sizeof(*code));
    code->count = count;
}

static struct LessonRasterCode *lesson_raster_alloc(byte count)
{
    struct LessonRasterCode *event = malloc(sizeof(*event));
    if (!event)
        lesson_hold();
    lesson_raster_build(event, count);
    return event;
}

static void lesson_raster_write(struct LessonRasterCode *code, byte index, volatile byte *address, byte value)
{
    code->write[index].address = address;
    code->write[index].value = value;
}

static void lesson_raster_data(struct LessonRasterCode *code, byte index, byte value)
{
    code->write[index].value = value;
}

static void lesson_raster_set(byte index, byte line, struct LessonRasterCode *code)
{
    lesson_raster_code[index] = code;
    lesson_raster_line[index] = line;
}

static void lesson_raster_move(byte index, byte line)
{
    lesson_raster_line[index] = line;
}

static void lesson_raster_sort(void)
{
    __asm volatile { php
        sei }
    byte count = 0;
    for (byte slot = 0; slot < LESSON_RASTER_EVENTS; ++slot)
    {
        if (lesson_raster_code[slot])
        {
            byte place = count++;
            while (place && lesson_raster_line[lesson_raster_order[place - 1]] > lesson_raster_line[slot])
            {
                lesson_raster_order[place] = lesson_raster_order[place - 1];
                --place;
            }
            lesson_raster_order[place] = slot;
        }
    }
    lesson_raster_count = count;
    __asm volatile { plp }
}

__hwinterrupt static void lesson_raster_interrupt(void)
{
    __asm { cld }
    m65_raster_irq_ack();
    const struct LessonRasterCode *code = lesson_raster_code[lesson_raster_order[lesson_raster_next]];
    for (byte i = 0; i < code->count; ++i)
    {
        volatile byte *address = code->write[i].address;
        if (address)
            *address = code->write[i].value;
    }
    if (++lesson_raster_next == lesson_raster_count)
    {
        lesson_raster_next = 0;
        ++lesson_raster_frames;
    }
    m65_raster_irq_compare(lesson_raster_line[lesson_raster_order[lesson_raster_next]]);
}

static void lesson_raster_start(void)
{
    m65_irq_vector_write((word)lesson_raster_interrupt);
    m65_raster_irq_arm(lesson_raster_line[lesson_raster_order[0]]);
    __asm { cli }
}

static void lesson_raster_wait(void)
{
    byte frame = lesson_raster_frames;
    while (frame == lesson_raster_frames)
        ;
}

#endif
