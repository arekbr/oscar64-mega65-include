#include <mega65/scrolling.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(512)

#define SCREEN ((volatile word *)0xc000)
#define ATTR ((volatile word *)0xd800)
#define COLUMNS 40
#define ROWS 25
#define TILE_RAM ((volatile byte *)0x4000)
#define FIRST_TILE (0x4000 / 64)
#define ATLAS_X 2
#define ART_X 22
#define TILE_Y 5

static void cell(byte x, byte y, word tile, byte foreground)
{
    word offset = (word)y * COLUMNS + x;
    SCREEN[offset] = tile;
    ATTR[offset] = (word)foreground << 8;
}

static void label(byte x, byte y, const char *line, byte ink)
{
    while (*line) {
        byte code = *line++;
        if (code >= 'A' && code <= 'Z')
            code -= 'A' - 1;
        cell(x++, y, code, ink);
    }
}

static byte orb_pixel(byte x, byte y)
{
    // An original procedural image. The circular profile alters the RGB
    // cube lookup, so neighboring pixels within one tile have distinct RGB.
    int dx = (int)x - 63;
    int dy = (int)y - 63;
    word distance = dx * dx + dy * dy;
    byte bands = (x ^ y) >> 3;
    if (distance > 3600)
        return ((x & 7) == 0 && (y & 7) == 0) ? 0x26 : 0;
    if (distance > 3025)
        return 0x22 + ((x + y) >> 3);
    return ((bands & 7) << 5) | (((x + y) >> 2) & 0x1c) | (y >> 5);
}

static void draw_tiles(void)
{
    volatile byte *swatch = TILE_RAM;
    volatile byte *orb = TILE_RAM + 256 * 64;
    word tile = FIRST_TILE;
    for (byte row = 0; row < 16; ++row) {
        for (byte column = 0; column < 16; ++column) {
            for (byte px = 0; px < 64; ++px)
                *swatch++ = (byte)tile;
            for (byte py = 0; py < 8; ++py) {
                for (byte px = 0; px < 8; ++px)
                    *orb++ = orb_pixel(column * 8 + px, row * 8 + py);
            }
            // FCM treats pixel $FF as the cell foreground. Point it
            // at palette entry $FF to display the full RGB cube.
            cell(ATLAS_X + column, TILE_Y + row, tile, 0xff);
            cell(ART_X + column, TILE_Y + row, tile + 256, 0xff);
            ++tile;
        }
    }
}

static void write_palette(void)
{
    // Palette 2 can be edited while keeping the sprite palette independent.
    // 8 red * 8 green * 4 blue intensities fill all 256 RGB entries.
    video_palette_select(2, 2, 3, 0);
    static const byte green_ramp[8] = {0, 50, 105, 154, 183, 210, 232, 252};
    for (word color = 0; color < 256; ++color) {
        byte red = (color >> 5) * 36;
        byte green = green_ramp[(color >> 2) & 7];
        byte blue = (color & 3) * 85;
        video_palette_rgb((byte)color, red, green, blue);
    }
}

int main(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.spr_enable = 0;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
    for (word index = 0; index < COLUMNS * ROWS; ++index) {
        SCREEN[index] = 32;
        ATTR[index] = 0xfc00;
    }

    draw_tiles();
    label(2, 1, "FULL COLOUR / 256 RGB INDICES", 0x0f);
    label(2, 3, "PALETTE ATLAS", 0x0e);
    label(22, 3, "ORBITAL STUDY", 0x0e);
    label(2, 22, "ONE BYTE PER PIXEL IN EACH FCM TILE", 0x0f);
    label(2, 23, "TILE ID X 64 POINTS AT 8 X 8 PIXELS", 0x0e);
    vic4.ctrl_a &= ~VIC3_CTRLA_CRAM2K;

    const struct M65TextLayout layout = {0xc000, 0, 80, COLUMNS, ROWS,
        M65_TEXT_CHR16 | M65_TEXT_FCLRHI};
    video_text_set(&layout);
    vic4.ctrl_b &= ~VIC3_CTRLB_ATTR;
    video_charset_set(0x2d000UL);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    write_palette();
    vic4.color_back = 0;
    vic4.color_border = 0;
    vic4.ctrl1 = 0x1b;
    for (;;)
        ;
}
