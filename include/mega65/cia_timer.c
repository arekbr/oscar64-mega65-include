#include "cia_timer.h"

void m65_cia_timer_a_start(struct CIA *cia, word latch, bool one_shot)
{
    volatile byte *timer = (volatile byte *)&cia->ta;
    byte control = cia->cra & 0xc0;

    cia->cra = control;
    timer[0] = (byte)latch;
    timer[1] = (byte)(latch >> 8);

    if (one_shot)
        control |= CIA_CR_ONESHOT;
    cia->cra = control | CIA_CR_FORCELOAD | CIA_CR_START;
}

void m65_cia_timer_a_stop(struct CIA *cia)
{
    cia->cra &= (byte)~CIA_CR_START;
}

word m65_cia_timer_a_read(struct CIA *cia)
{
    volatile byte *timer = (volatile byte *)&cia->ta;
    byte high, low;

    do {
        high = timer[1];
        low = timer[0];
    } while (high != timer[1]);

    return ((word)high << 8) | low;
}
