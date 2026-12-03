#include <mega65/controls.h>
#include <mega65/raster.h>
#include <mega65/scrolling.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#define COLUMNS 40
#define ROWS 25
#define SCREEN ((volatile word *)0xc000)
#define COLOR ((volatile word *)0xd800)
#define TILES ((volatile byte *)0x4000)
#define FIRST_TILE (0x4000 / 64)

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(256)

static const struct M65TextLayout layout = {
    0xc000, 0, COLUMNS * 2, COLUMNS, ROWS, M65_TEXT_CHR16 | M65_TEXT_FCLRHI
};

static void text_at(byte x, byte y, const char *text)
{
    volatile word *cell = SCREEN + (word)y * COLUMNS + x;
    while (*text) {
        byte ch = *text++;
        *cell++ = ch >= 'A' && ch <= 'Z' ? ch - '@' : ch;
    }
}

static void write_palette(byte bank)
{
    video_palette_select(bank, 1, 0, 0);
    video_palette_rgb(0, 10, 14, 28);
    video_palette_rgb(15, 232, 241, 252);
    for (byte shade = 0; shade < 16; ++shade) {
        byte index = 0x20 + shade;
        if (bank == 1)
            video_palette_rgb(index, 60 + shade * 12, 14 + shade * 10, 22 + shade * 3);
        else
            video_palette_rgb(index, 12 + shade * 5, 38 + shade * 12, 70 + shade * 11);
    }
}

static void draw_card(void)
{
    volatile byte *pixel = TILES;
    for (byte tile = 0; tile < 8; ++tile)
        for (byte y = 0; y < 8; ++y)
            for (byte x = 0; x < 8; ++x)
                *pixel++ = 0x20 + ((x + y + tile * 2) & 15);

    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
    for (word i = 0; i < COLUMNS * ROWS; ++i) {
        SCREEN[i] = 32;
        COLOR[i] = 0x0f00;
    }
    for (byte y = 4; y < 20; ++y)
        for (byte x = 4; x < 36; ++x)
            SCREEN[(word)y * COLUMNS + x] = FIRST_TILE + ((x + 2 * y) & 7);
    text_at(4, 1, "PALETTE BANKS");
    text_at(4, 22, "1  COPPER            2  GLACIER");
    vic4.ctrl_a &= ~VIC3_CTRLA_CRAM2K;
}

int main(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.spr_enable = 0;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    draw_card();
    video_text_set(&layout);
    vic4.ctrl_b &= ~VIC3_CTRLB_ATTR;
    video_charset_set(0x2d000UL);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);
    write_palette(1);
    write_palette(2);
    video_palette_select(3, 1, 0, 0);
    vic4.color_back = 0;
    vic4.color_border = 0;
    vic4.ctrl1 = 0x1b;

    for (;;) {
        byte key = controls_key_read();
        if (key == '1' || key == '2') {
            m65_raster_wait_frame();
            video_palette_select(3, key - '0', 0, 0);
        }
    }
}
