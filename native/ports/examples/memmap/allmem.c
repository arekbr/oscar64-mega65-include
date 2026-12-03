#include <mega65/memory_map.h>
#include <stdio.h>

#pragma region(main, 0x2080, M65_SYS_MAP_WINDOW, , , {code, data, bss, heap, stack})

int main(void)
{
    volatile byte *const window = (volatile byte *)M65_SYS_MAP_WINDOW;
    window[0] = 0x33;
    window[M65_SYS_MAP_SIZE - 1] = 0xcc;

    __asm {
        php
        sei
    }

    bool ok = !m65_map_sys_window(0x040001ul) && !m65_map_sys_window(0x020000ul);
    for (byte page = 0; page < 16 && ok; ++page)
    {
        unsigned long physical = 0x040000ul + (unsigned long)page * M65_SYS_MAP_SIZE;
        ok = m65_map_sys_window(physical);
        if (ok)
            for (word i = 0; i < M65_SYS_MAP_SIZE; ++i)
                window[i] = (byte)i ^ (0x50 + page);
    }

    for (byte page = 0; page < 16 && ok; ++page)
    {
        unsigned long physical = 0x040000ul + (unsigned long)page * M65_SYS_MAP_SIZE;
        ok = m65_map_sys_window(physical);
        if (ok)
            for (word i = 0; i < M65_SYS_MAP_SIZE && ok; ++i)
                ok = window[i] == ((byte)i ^ (0x50 + page));
    }

    m65_map_sys_restore();
    __asm {
        plp
    }
    if (!ok || window[0] != 0x33 || window[M65_SYS_MAP_SIZE - 1] != 0xcc)
    {
        puts("MEMORY MAP ERROR");
        return 1;
    }
    puts("128 KIB CHIP RAM VERIFIED AND SYS MAP RESTORED");
    return 0;
}
