#include <mega65/controls.h>
#include <mega65/raster.h>
#include <mega65/scrolling.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(512)

#define SCREEN ((volatile word *)0xc000)
#define ATTR ((volatile word *)0xd800)
#define TILE_RAM ((volatile byte *)0x4000)
#define FIRST_TILE (0x4000 / 64)
#define COLUMNS 40
#define ROWS 25
#define FULL_COLOR_INK 0x12
#define SEAM_ALPHA 0x20
#define LENS_SIZE 12
#define LENS_TILES (LENS_SIZE * LENS_SIZE)
#define SWATCH_TILE (FIRST_TILE + LENS_TILES * 2)

static const byte opacity[8] = {0, 32, 64, 96, 128, 160, 224, 255};

static void cell(byte x, byte y, word tile, byte ink, byte flags)
{
    word offset = (word)y * COLUMNS + x;
    SCREEN[offset] = tile;
    ATTR[offset] = ((word)ink << 8) | flags;
}

static void label(byte x, byte y, const char *line, byte ink)
{
    while (*line) {
        byte code = *line++;
        if (code >= 'A' && code <= 'Z')
            code -= 'A' - 1;
        cell(x++, y, code, ink, 0);
    }
}

static byte curve(word distance, word inner, word outer)
{
    if (distance <= inner || distance >= outer)
        return 0;
    word from_inner = distance - inner;
    word from_outer = outer - distance;
    word rise = from_inner < from_outer ? from_inner : from_outer;
    return rise >= 128 ? 255 : (byte)(rise * 2);
}

static byte lens_mask(byte x, byte y)
{
    byte dx = x < 47 ? 47 - x : x - 47;
    byte dy = y < 47 ? 47 - y : y - 47;
    word squared = (word)dx * dx + (word)dy * dy;
    byte rim = curve(squared, 1435, 1940);
    byte inner = curve(squared, 961, 1112);
    byte focus = squared < 600 ? (byte)(30 + ((600 - squared) >> 3)) : 0;
    if (x + 1 >= y && y + 1 >= x && squared < 940)
        focus = 225;
    word sum = (word)x + y;
    if (sum >= 93 && sum <= 95 && squared < 760)
        focus = 175;
    if (squared < 16)
        focus = 255;
    byte rings = rim > inner ? rim : inner;
    return rings > focus ? rings : focus;
}

static void draw_lenses(void)
{
    volatile byte *hard = TILE_RAM;
    volatile byte *smooth = TILE_RAM + LENS_TILES * 64;
    word tile = FIRST_TILE;
    for (byte row = 0; row < LENS_SIZE; ++row) {
        for (byte column = 0; column < LENS_SIZE; ++column) {
            for (byte py = 0; py < 8; ++py) {
                for (byte px = 0; px < 8; ++px) {
                    byte value = lens_mask(column * 8 + px, row * 8 + py);
                    *hard++ = value >= 128 ? 255 : 0;
                    *smooth++ = value;
                }
            }
            cell(4 + column, 5 + row, tile, FULL_COLOR_INK, 0);
            cell(24 + column, 5 + row, tile + LENS_TILES, FULL_COLOR_INK, SEAM_ALPHA);
            ++tile;
        }
    }

    // One tile per sampled opacity. Repeat it over three cells to
    // make each of the eight levels visible without scaling the mask.
    for (byte level = 0; level < 8; ++level) {
        for (byte px = 0; px < 64; ++px)
            *smooth++ = opacity[level];
        for (byte column = 0; column < 3; ++column)
            cell(8 + 3 * level + column, 20, SWATCH_TILE + level, FULL_COLOR_INK, SEAM_ALPHA);
    }
}

static void theme(bool warm)
{
    if (warm) {
        video_palette_rgb(0x10, 52, 18, 30);
        video_palette_rgb(0x11, 20, 7, 16);
        video_palette_rgb(FULL_COLOR_INK, 254, 145, 110);
        video_palette_rgb(0x05, 253, 192, 154);
        video_palette_rgb(0x06, 189, 109, 125);
    } else {
        video_palette_rgb(0x10, 14, 24, 48);
        video_palette_rgb(0x11, 7, 12, 24);
        video_palette_rgb(FULL_COLOR_INK, 222, 246, 254);
        video_palette_rgb(0x05, 156, 233, 255);
        video_palette_rgb(0x06, 105, 163, 194);
    }
}

int main(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.spr_enable = 0;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;

    for (word i = 0; i < COLUMNS * ROWS; ++i) {
        SCREEN[i] = 32;
        ATTR[i] = 0x0500;
    }
    label(3, 1, "GLASS SIGNAL / VIC-IV ALPHA LAB", 0x05);
    label(5, 3, "HARD EDGES", 0x06);
    label(24, 3, "HARDWARE ALPHA", 0x06);
    draw_lenses();
    label(8, 18, "FCM OPACITY / EIGHT STEPS", 0x05);
    label(8, 21, "00 20 40 60 80 A0 E0 FF", 0x06);
    label(3, 23, "SPACE: SWITCH PALETTE", 0x05);
    vic4.ctrl_a &= (byte)~VIC3_CTRLA_CRAM2K;

    const struct M65TextLayout layout = {0xc000, 0, 80, COLUMNS, ROWS,
        M65_TEXT_CHR16 | M65_TEXT_FCLRHI};
    video_text_set(&layout);
    vic4.ctrl_b &= (byte)~VIC3_CTRLB_ATTR;
    video_charset_set(0x2d000UL);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_palette_select(0, 0, 2, 1);
    theme(false);
    vic4.color_back = 0x10;
    vic4.color_border = 0x11;
    vic4.ctrl_c |= VIC4_CTRLC_ALPHEN;
    vic4.ctrl1 = 0x1b;

    bool warm = false;
    for (;;) {
        m65_raster_wait_frame();
        if (controls_key_read() == ' ') {
            warm = !warm;
            theme(warm);
        }
    }
}
