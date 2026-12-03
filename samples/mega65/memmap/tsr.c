#include <c64/types.h>
#include <stdio.h>
#include <string.h>

#pragma region(main, 0x2080, 0x8000, , , {code, data, bss, heap, stack})

// Resident code linked for $9000, with its PETSCII string at $9010.
static const byte resident[] = {
    0xa2, 0x00,             // LDX #0
    0xbd, 0x10, 0x90,       // .loop: LDA $9010,X
    0xf0, 0x08,             // BEQ .done
    0xda,                   // PHX
    0x20, 0xd2, 0xff,       // JSR BSOUT
    0xfa, 0xe8,             // PLX, INX
    0xd0, 0xf3,             // BNE .loop
    0x60,                   // .done: RTS
    0x48, 0x45, 0x4c, 0x4c, 0x4f, 0x20, 0x57, 0x4f, 0x52, 0x4c, 0x44, 13, 0
};

int main(void)
{
    memcpy((byte *)0x9000, resident, sizeof(resident));
    puts("RESIDENT READY. TYPE SYS 36864");
    return 0;
}
