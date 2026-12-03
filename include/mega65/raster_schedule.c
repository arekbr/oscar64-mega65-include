#include "raster_schedule.h"
#include "raster.h"
#include "vic4.h"

#define RASTER_IRQ 0x01

static const struct M65RasterEvent *schedule;
static volatile byte event_count;
static byte next_event;
static volatile byte frames;
static const struct M65RasterEvent * volatile pending_schedule;
static volatile byte pending_count;
static word old_irq_vector;
static byte old_compare_mode;

__hwinterrupt static void schedule_irq(void)
{
    __asm { cld }
    if (!(vic4_irq_status() & RASTER_IRQ))
        return;

    m65_raster_irq_ack();
    const struct M65RasterEvent *event = schedule + next_event;
    const struct M65RasterWrite *write = event->writes;
    for (byte i = 0; i < event->count; ++i) {
        *write->address = write->value;
        ++write;
    }
    if (++next_event == event_count) {
        next_event = 0;
        if (pending_count) {
            schedule = pending_schedule;
            event_count = pending_count;
            pending_count = 0;
        }
        ++frames;
    }
    m65_raster_irq_compare(schedule[next_event].line);
}

static bool valid_events(const struct M65RasterEvent *events, byte count)
{
    if (!events || !count)
        return false;
    word previous = 0;
    for (byte i = 0; i < count; ++i) {
        const struct M65RasterEvent *event = events + i;
        if (event->line >= 512 || (i && event->line <= previous) ||
            (event->count && !event->writes))
            return false;
        previous = event->line;
    }
    return true;
}

bool m65_raster_schedule_start(const struct M65RasterEvent *events, byte count)
{
    if (event_count || (vic4.intr_enable & RASTER_IRQ) || !valid_events(events, count))
        return false;

    schedule = events;
    event_count = count;
    frames = next_event = 0;
    pending_count = 0;
    old_compare_mode = vic4.rascmp_hi;
    old_irq_vector = m65_irq_vector_read();
    m65_irq_vector_write((word)schedule_irq);
    m65_raster_irq_arm(events[0].line);
    return true;
}

bool m65_raster_schedule_queue(const struct M65RasterEvent *events, byte count)
{
    if (!valid_events(events, count))
        return false;
    __asm volatile {
        php
        sei
    }
    bool accepted = event_count && !pending_count;
    if (accepted) {
        pending_schedule = events;
        pending_count = count;
    }
    __asm volatile { plp }
    return accepted;
}

void m65_raster_schedule_stop(void)
{
    if (!event_count)
        return;

    m65_raster_irq_disarm();
    m65_irq_vector_write(old_irq_vector);
    vic4.rascmp_hi = old_compare_mode;
    event_count = 0;
}

byte m65_raster_schedule_frame(void)
{
    return frames;
}
