#ifndef MEGA65_CIA_TIMER_H
#define MEGA65_CIA_TIMER_H

#include <mega65/cia.h>

// Requires CIA I/O mapped and ownership of Timer A in that CIA. Load latch
// low byte first, then high. Start the Phi2 timer in continuous or one-shot
// mode, with timer output to PB6 disabled. Keep TOD frequency and serial
// direction. The caller manages ICR masks and acknowledges IRQs by reading ICR.
void m65_cia_timer_a_start(struct CIA *cia, word latch, bool one_shot);
void m65_cia_timer_a_stop(struct CIA *cia);

// Coherent counter sample, assuming the timer doesn't traverse an entire
// count or reload to the same high byte between register reads.
word m65_cia_timer_a_read(struct CIA *cia);

#pragma compile("cia_timer.c")
#endif
