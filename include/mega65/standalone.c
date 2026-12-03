#include "standalone.h"
#include "cia.h"
#include "io.h"
#include "vic4.h"

void m65_take_machine(void)
{
    // Drop the MAP established by BASIC's SYS, leaving code and stack in
    // bank-zero RAM. NB: Oscar64 emits the 45GS02 instructions as bytes.
    __asm volatile {
        sei
        lda #0
        tax
        tay
        byt $a3, $00    // LDZ #0
        byt $5c, $ea    // MAP, EOM
    }

    io_select_mega65();
    (*(volatile byte *)0) |= 7;
    (*(volatile byte *)1) = ((*(volatile byte *)1) & 0xf8) | 5;
    vic4.ctrl_a &= (byte)~(VIC3_CTRLA_ROM8 | VIC3_CTRLA_ROMA | VIC3_CTRLA_ROMC
                          | VIC3_CTRLA_ROME | VIC3_CTRLA_CROM9 | VIC3_CTRLA_CRAM2K);
    vic4.intr_enable = 0;
    vic4_irq_ack(0x0f);
    cia_icr_write_mask(cia1, 0x1f);
    cia_icr_write_mask(cia2, 0x1f);
    cia_icr_read(cia1);
    cia_icr_read(cia2);
}
