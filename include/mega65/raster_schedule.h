#ifndef MEGA65_RASTER_SCHEDULE_H
#define MEGA65_RASTER_SCHEDULE_H

#include <c64/types.h>

struct M65RasterWrite {
    volatile byte *address;
    byte value;
};

struct M65RasterEvent {
    word line;
    const struct M65RasterWrite *writes;
    byte count;
};

// A standalone schedule owns the raw hardware IRQ vector and VIC raster
// compare. Enter and leave with CPU IRQs masked, MEGA65 MMIO and writable
// vector RAM visible, and every other IRQ source disabled, including VIC-IV
// extended IRQs. NMI belongs to
// the caller. Lines must be reachable and strictly increasing. Keep the
// event and write lists mapped, with enough time between events for all
// writes. Disarm the hardware compare before starting.
// Stop restores the IRQ vector. Callers program their own next compare line.
bool m65_raster_schedule_start(const struct M65RasterEvent *events, byte count);
void m65_raster_schedule_stop(void);

// Submit a replacement from the mainline without changing the caller's IRQ
// state. The IRQ switches lists after the last current event has run.
// Returns false for an invalid list, stopped schedule, or pending replacement.
// Keep submitted memory mapped and immutable while pending or active.
bool m65_raster_schedule_queue(const struct M65RasterEvent *events, byte count);

// Complete passes through the event list, modulo 256.
byte m65_raster_schedule_frame(void);

#pragma compile("raster_schedule.c")
#endif
