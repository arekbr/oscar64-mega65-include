#ifndef MEGA65_RASTER_H
#define MEGA65_RASTER_H

#include <c64/types.h>

// Logical VIC-II raster and physical VIC-IV raster. The latter requires
// MEGA65 I/O. Both sample the high register before and after the low byte.
word m65_raster_line(void);
word m65_raster_physical_line(void);

// Wait for the next wrap by observing the logical raster high bit set and
// then clear. Requires a running PAL or NTSC raster with standard numbering.
void m65_raster_wait_frame(void);

// Arm requires MEGA65 I/O and selects logical VIC-II compare. Line must
// fit 9 bits and occur in the video standard. Call with CPU IRQs masked
// or from the handler. Other VIC masks are preserved. Disarm masks and
// acknowledges the raster source, leaving the programmed compare in place.
// Turn off HOTREG before writing $D011 in a custom VIC-IV video layout.
void m65_raster_irq_arm(word line);
void m65_raster_irq_compare(word line);
void m65_raster_irq_ack(void);
void m65_raster_irq_disarm(void);

// Raw hardware IRQ vector. Caller must map writable RAM at $FFFE-$FFFF,
// keep CPU IRQs masked during vector access, and install an RTI handler.
// The vector is independent of the ROM's indirect IRQ vector.
word m65_irq_vector_read(void);
void m65_irq_vector_write(word handler);

#pragma compile("raster.c")
#endif
