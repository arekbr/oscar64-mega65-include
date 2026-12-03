#include <mega65/kernal.h>
#include <gfx/bitmap.h>
#include <stdio.h>
#include <string.h>

#pragma region(main, 0x2080, 0xa000, , , {code, data, bss, heap, stack})

#define BITMAP ((byte *)0xa000)
#define BITMAP_SIZE 8000

int main(void)
{
    Bitmap bitmap, brush;
    char brush_pixels[32] = { 0 };
    ClipRect image_bounds = { 0, 0, 320, 200 };
    ClipRect brush_bounds = { 0, 0, 16, 16 };

    memset(BITMAP, 0, BITMAP_SIZE);
    bm_init(&bitmap, (char *)BITMAP, 40, 25);
    bm_init(&brush, brush_pixels, 2, 2);
    bm_circle_fill(&brush, &brush_bounds, 7, 7, 6, NineShadesOfGrey[8]);
    bm_circle_fill(&bitmap, &image_bounds, 160, 100, 90, NineShadesOfGrey[8]);
    bm_circle_fill(&bitmap, &image_bounds, 120, 80, 20, NineShadesOfGrey[0]);
    bm_circle_fill(&bitmap, &image_bounds, 200, 80, 20, NineShadesOfGrey[0]);
    for (int x = -40; x <= 40; x += 4)
    {
        int y = bm_usqrt(50 * 50 - x * x);
        bm_bitblit(&bitmap, &image_bounds, 153 + x, 100 + y,
                   &brush, 0, 0, 15, 15, 0, BLTOP_AND_NOT);
    }

    byte error = m65_kernal_write_file(8, 2, "@0:TESTIMAGE,P,W", BITMAP, BITMAP_SIZE);
    if (error)
        printf("TESTIMAGE ERROR %u\n", error);
    else
        puts("TESTIMAGE WRITTEN");
    return error;
}
