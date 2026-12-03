#ifndef MEGA65_AUDIO_H
#define MEGA65_AUDIO_H

#include <mega65/sid.h>

// Play a triangle tone on voice 1 of SID 1, 2, 3 or 4. Frequency is the
// raw 16-bit phase increment. Requires MEGA65 I/O and ownership of the SID.
// Sets the selected SID's volume to 15 and disables its filter routing.
// The mixer coefficients and the other voices' registers are preserved.
// A chip number outside 1..4 returns false without touching I/O.
bool audio_sid_play(byte chip, word frequency);

// Release voice 1 of the chosen SID, using the envelope set by play.
// The release is asynchronous and the mixer and volume remain as set.
// A chip number outside 1..4 returns false without touching I/O.
bool audio_sid_stop(byte chip);

#pragma compile("audio.c")

#endif
