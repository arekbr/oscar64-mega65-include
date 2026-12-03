#include "memory_map.h"

// Oscar64 does not recognize the side effect of the raw MAP opcode.
#pragma optimize(push)
#pragma optimize(0)
static __noinline void apply_sys_low(byte offset_low, byte flags_offset_high)
{
    __asm {
        lda offset_low
        ldx flags_offset_high
        ldy #0
        byt $a3, $83     // LDZ #$83: keep the native KERNAL at $E000-$FFFF
        byt $5c, $ea     // MAP, EOM
    }
}
#pragma optimize(pop)

bool m65_map_sys_window(unsigned long physical_address)
{
    if ((physical_address & (M65_SYS_MAP_SIZE - 1))
        || physical_address < M65_SYS_MAP_WINDOW
        || (physical_address >= 0x00020000ul && physical_address < 0x00040000ul)
        || physical_address >= 0x00060000ul)
        return false;

    unsigned long offset = physical_address - M65_SYS_MAP_WINDOW;
    apply_sys_low((byte)(offset >> 8), 0x80 | (byte)(offset >> 16));
    return true;
}

void m65_map_sys_restore(void)
{
    apply_sys_low(0, 0xe0);
}
