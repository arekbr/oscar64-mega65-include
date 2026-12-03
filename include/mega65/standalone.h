#ifndef MEGA65_STANDALONE_H
#define MEGA65_STANDALONE_H

// Take over a bank-zero native SYS program for a standalone demo. The
// caller owns the CPU address map, I/O, IRQ vector and video registers
// until reset. Do not call KERNAL or return to BASIC after this call.
// The VIC-IV personality, the bank-zero RAM map and the 1 KiB Color RAM
// CPU window at $D800 are active. CPU, VIC and CIA interrupts are masked.
void m65_take_machine(void);

#pragma compile("standalone.c")

#endif
