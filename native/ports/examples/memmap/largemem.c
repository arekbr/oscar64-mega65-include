#include <mega65/vic4.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma region(main, 0x2080, 0xd000, , , {code, data, bss, heap, stack})

static byte *blocks[44];

int main(void)
{
    byte old_banking = vic4.ctrl_a;
    vic4.ctrl_a &= ~VIC3_CTRLA_ROMC;
    byte count = 0;
    byte *data;
    while ((data = (byte *)malloc(1024)))
    {
        blocks[count] = data;
        memset(data, 0xa0 ^ count, 1024);
        ++count;
    }

    bool ok = count > 32;
    for (byte block = 0; block < count && ok; ++block)
        for (word offset = 0; offset < 1024 && ok; ++offset)
            ok = blocks[block][offset] == (0xa0 ^ block);

    if (ok)
        printf("ALLOCATED %u KIB FROM %04X TO %04X\n",
               count, (word)blocks[0], (word)blocks[count - 1] + 1023);
    else
        puts("HEAP DATA ERROR");
    vic4.ctrl_a = old_banking;
    return ok ? 0 : 1;
}
