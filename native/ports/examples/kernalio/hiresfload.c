#include <mega65/kernal.h>
#include <mega65/lzo.h>
#include <stdio.h>
#include "bitmap_view.h"

static byte archive[10100];
static byte extra_colors[CELL_COUNT];

int main(void)
{
    word size;
    if (m65_kernal_read_file(8, 2, "BLUMBA2,P,R", archive, sizeof(archive), &size))
    {
        puts("CANNOT READ BLUMBA2");
        return 1;
    }

    word bitmap_size = m65_lzo_expand(archive, size, BITMAP, BITMAP_SIZE);
    word screen_size = m65_lzo_expand(archive + bitmap_size, size - bitmap_size,
                                     SCREEN_COLORS, CELL_COUNT);
    word offset = bitmap_size + screen_size;
    word color_size = m65_lzo_expand(archive + offset, size - offset, extra_colors, CELL_COUNT);
    if (!bitmap_size || !screen_size || !color_size || offset + color_size != size)
    {
        puts("INVALID BLUMBA2 STREAMS");
        return 1;
    }

    show_bitmap(extra_colors);
    puts("BLUMBA2 SHOWN");
    return 0;
}
