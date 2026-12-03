#include <mega65/kernal.h>
#include <stdio.h>
#include <string.h>
#include "bitmap_view.h"

int main(void)
{
    word length;
    byte error = m65_kernal_read_file(8, 2, "TESTIMAGE,P,R",
                                     BITMAP, BITMAP_SIZE, &length);
    if (error || length != BITMAP_SIZE)
    {
        printf("TESTIMAGE ERROR %u, %u BYTES\n", error, length);
        return 1;
    }
    memset(SCREEN_COLORS, 0x70, CELL_COUNT);
    show_bitmap(0);
    puts("TESTIMAGE SHOWN");
    return 0;
}
