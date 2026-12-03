#ifndef MEGA65_TUTORIAL_CLOCK_H
#define MEGA65_TUTORIAL_CLOCK_H

#include <mega65/cia.h>
#include <mega65/io.h>
#include <mega65/vic4.h>

// BASIC 65 ROM 920413 runs CIA2 Timer A with a $FFFF reload and uses
// Timer B to count its underflows. The benchmarks sample that down-counter.
static unsigned long lesson_clock(void)
{
    io_select_mega65();
    byte old_io_map = vic4.ctrl_a;
    vic4.ctrl_a &= (byte)~VIC3_CTRLA_CRAM2K;
    word high, low;
    do
    {
        high = cia2.tb;
        low = cia2.ta;
    } while (high != cia2.tb);
    vic4.ctrl_a = old_io_map;
    return ((unsigned long)high << 16) | low;
}

#endif
