#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/raster.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

// Two screen lists and one shared Color RAM list. CHRCOUNT determines how
// many list entries VIC-IV fetches, even though H320 shows only 320 pixels.
#define SCREEN_A        0x4000
#define SCREEN_B        0x5400
#define ART_ADDRESS     0x7a00
#define ART_GLYPH       (ART_ADDRESS / 64)
#define COLOR_LIST      0x6700
#define SCREEN_ROWS     25
#define SKY_COLUMNS     40
#define LAYER_COLUMNS   21
#define FAR_GOTO        SKY_COLUMNS
#define NEAR_GOTO       (FAR_GOTO + 1 + LAYER_COLUMNS)
#define CRAFT_GOTO      (NEAR_GOTO + 1 + LAYER_COLUMNS)
#define CRAFT_COLUMNS   6
#define CRAFT_ROWS      3
#define CRAFT_ROW       11
#define END_GOTO        (CRAFT_GOTO + 1 + CRAFT_COLUMNS)
#define ROW_ENTRIES     (END_GOTO + 2)
#define ROW_BYTES       (ROW_ENTRIES * 2)
#define FAR_ROW         9
#define FAR_ROWS        8
#define NEAR_ROW        13
#define NEAR_ROWS       9
#define MAP_COLUMNS     16
#define EMPTY_TILE      0
#define SKY_TILE        1
#define STAR_TILE       (SKY_TILE + SCREEN_ROWS)
#define STAR_ROWS       11
#define MOON_TILE       (STAR_TILE + STAR_ROWS)
#define FAR_TILE        (MOON_TILE + 16)
#define NEAR_TILE       (FAR_TILE + MAP_COLUMNS * FAR_ROWS)
#define CRAFT_TILE      (NEAR_TILE + MAP_COLUMNS * NEAR_ROWS)
#define GOTO_TRANSPARENT 0x80
#define RAM8(address)   ((volatile byte *)(address))
#define RAM16(address)  ((volatile word *)(address))

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(256)

struct ColorCopy
{
    volatile byte format, target_mb_option, target_mb, end;
    struct DMAJobF018B job;
};

static struct ColorCopy color_copy;
static const byte tower_height[MAP_COLUMNS] = {
    27, 44, 44, 21, 28, 38, 38, 16, 29, 48, 48, 29, 17, 40, 32, 19
};
static const byte ridge_height[MAP_COLUMNS] = {
    177, 154, 134, 111, 92, 113, 144, 161, 133, 119, 106, 133, 159, 194, 214, 200
};
static const byte rail_depth[16] = {
    0, 1, 2, 4, 6, 9, 12, 16, 20, 25, 30, 36, 42, 49, 56, 64
};

static void upload_color_list(void)
{
    // $FF:8:0000 is the physical Color RAM base. The CPU window exposes
    // only its first 1/2 KiB, so transfer the whole attribute list by DMA.
    color_copy.format = DMA_OPT_F018B;
    color_copy.target_mb_option = DMA_OPT_DST_MB;
    color_copy.target_mb = 0xff;
    color_copy.end = DMA_OPT_END;
    color_copy.job.command = DMA_CMD_COPY;
    color_copy.job.count = ROW_BYTES * SCREEN_ROWS;
    color_copy.job.src = COLOR_LIST;
    color_copy.job.src_bank = 0;
    color_copy.job.dst = 0;
    color_copy.job.dst_bank = 8;
    color_copy.job.sub_command = DMA_SUB_SRC_LINEAR | DMA_SUB_DST_LINEAR;
    color_copy.job.modulo = 0;
    dmagic_start_enhanced((word)&color_copy);
}

static void palette(void)
{
    video_palette_select(1, 1, 0, 0);
    video_palette_rgb(0, 8, 8, 18);
    // FCM sky, from midnight violet to the last warm glow on the horizon.
    for (byte i = 0; i < 32; ++i)
    {
        video_palette_rgb(0x20 + i, 12 + i * 2, 9 + i, 34 + i * 2);
        video_palette_rgb(0x80 + i, 76 + i * 4, 28 + i * 2, 67 + i);
    }
    video_palette_rgb(0x70, 95, 137, 186);
    video_palette_rgb(0x71, 134, 195, 220);
    video_palette_rgb(0x72, 198, 234, 239);
    video_palette_rgb(0x73, 255, 242, 211);
    video_palette_rgb(0x74, 236, 220, 193);
    video_palette_rgb(0x75, 186, 152, 162);
    video_palette_rgb(0x76, 148, 105, 134);
    video_palette_rgb(0x77, 255, 249, 228);

    // Independent 16-entry NCM ramps for terrain, buildings and rail deck.
    video_palette_rgb(0x41, 25, 20, 50);
    video_palette_rgb(0x42, 37, 31, 72);
    video_palette_rgb(0x43, 61, 43, 95);
    video_palette_rgb(0x44, 103, 53, 121);
    video_palette_rgb(0x45, 154, 82, 147);
    video_palette_rgb(0x61, 10, 13, 30);
    video_palette_rgb(0x62, 18, 24, 49);
    video_palette_rgb(0x63, 24, 34, 63);
    video_palette_rgb(0x64, 32, 50, 79);
    video_palette_rgb(0x65, 64, 182, 191);
    video_palette_rgb(0x66, 157, 241, 238);
    video_palette_rgb(0x67, 211, 124, 91);
    video_palette_rgb(0x68, 244, 202, 125);
    video_palette_rgb(0x69, 75, 78, 124);
    video_palette_rgb(0x6a, 146, 98, 177);
    video_palette_rgb(0x6b, 39, 68, 114);
    video_palette_rgb(0x6c, 89, 205, 230);
    video_palette_rgb(0x6d, 192, 249, 250);

    video_palette_rgb(0xb0, 62, 54, 105);
    video_palette_rgb(0xb1, 142, 122, 176);
    video_palette_rgb(0xb2, 205, 196, 221);
    video_palette_rgb(0xb3, 245, 237, 218);
    video_palette_rgb(0xb4, 29, 89, 134);
    video_palette_rgb(0xb5, 95, 190, 213);
    video_palette_rgb(0xb6, 198, 250, 243);
    video_palette_rgb(0xb7, 250, 158, 163);
}

static byte sky_pixel(byte y)
{
    if (y < 88)
        return 0x20 + (y >> 2);
    if (y < 118)
        return 0x80 + (y - 88);
    if (y < 148)
        return 0x80 + (147 - y);
    return 0x20 + ((199 - y) >> 3);
}

static void draw_sky_tiles(void)
{
    for (byte row = 0; row < SCREEN_ROWS; ++row)
    {
        volatile byte *tile = RAM8(ART_ADDRESS + (word)(SKY_TILE + row) * 64);
        for (byte y = 0; y < 8; ++y)
            for (byte x = 0; x < 8; ++x)
                *tile++ = sky_pixel(row * 8 + y);
    }
    for (byte row = 0; row < STAR_ROWS; ++row)
    {
        volatile byte *tile = RAM8(ART_ADDRESS + (word)(STAR_TILE + row) * 64);
        byte star_x = (5 * row + 2) & 7;
        byte star_y = (3 * row + 3) & 7;
        for (byte y = 0; y < 8; ++y)
            for (byte x = 0; x < 8; ++x)
                *tile++ = y == star_y && x == star_x ? 0x70 + (row & 3) : sky_pixel(row * 8 + y);
    }
    for (byte row = 0; row < 4; ++row)
    {
        for (byte column = 0; column < 4; ++column)
        {
            volatile byte *tile = RAM8(ART_ADDRESS + (word)(MOON_TILE + row * 4 + column) * 64);
            for (byte y = 0; y < 8; ++y)
            {
                for (byte x = 0; x < 8; ++x)
                {
                    int dx = (int)column * 8 + x - 15;
                    int dy = (int)row * 8 + y - 15;
                    unsigned distance = dx * dx + dy * dy;
                    byte rgb = sky_pixel((row + 3) * 8 + y);
                    if (distance < 144)
                        rgb = dx + dy < -5 ? 0x77 : dx + dy < 6 ? 0x74 : 0x75;
                    else if (distance < 157)
                        rgb = 0x76;
                    else if (distance < 177)
                        rgb = 0x70;
                    *tile++ = rgb;
                }
            }
        }
    }
}

static byte terrain_pixel(byte column, byte x, byte y)
{
    // Interpolate neighbouring ridge samples in four-bit fixed point.
    word height = (word)(16 - x) * ridge_height[column]
        + (word)x * ridge_height[(column + 1) & (MAP_COLUMNS - 1)];
    byte crest = height >> 6;
    if (y < crest)
        return 0;
    if (y == crest)
        return 5;
    if (y < crest + 5)
        return 4;
    if (y < crest + 11)
        return 3;
    return y < crest + 22 ? 2 : 1;
}

static byte town_pixel(byte column, byte x, byte y)
{
    if (y >= 54)
    {
        byte depth = y - 54;
        if (depth == 1 || depth == 15)
            return 13;
        if (depth == 2 || depth == 16)
            return 12;
        if (depth == 0 || depth == 3 || depth == 14 || depth == 17)
            return 11;
        return ((x + rail_depth[depth - 1]) & 15) == 0 ? 9 : 2;
    }
    byte rooftop = 52 - tower_height[column];
    if (y < rooftop)
    {
        if (x != 8 || y + 5 < rooftop || (column & 3) != 1)
            return 0;
        return y + 5 == rooftop ? 8 : 10;
    }
    if (x == 0 || x == 15)
        return 0;
    if (y == rooftop)
        return column & 1 ? 10 : 9;
    if (x == 1 || x == 14)
        return 4;
    if ((y & 3) < 2 && (x & 3) > 1)
    {
        byte window = (column + (y >> 2) + (x >> 2)) & 7;
        if (window >= 4)
            return window + 1;
    }
    return x < 8 ? 2 : 3;
}

static void draw_layer_tiles(bool foreground)
{
    byte rows = foreground ? NEAR_ROWS : FAR_ROWS;
    word first = foreground ? NEAR_TILE : FAR_TILE;
    for (byte row = 0; row < rows; ++row)
    {
        for (byte column = 0; column < MAP_COLUMNS; ++column)
        {
            word id = first + (word)row * MAP_COLUMNS + column;
            volatile byte *tile = RAM8(ART_ADDRESS + id * 64);
            for (byte y = 0; y < 8; ++y)
            {
                byte world_y = row * 8 + y;
                for (byte x = 0; x < 16; x += 2)
                {
                    byte lo, hi;
                    if (foreground)
                    {
                        lo = town_pixel(column, x, world_y);
                        hi = town_pixel(column, x + 1, world_y);
                    }
                    else
                    {
                        lo = terrain_pixel(column, x, world_y);
                        hi = terrain_pixel(column, x + 1, world_y);
                    }
                    *tile++ = lo | (hi << 4);
                }
            }
        }
    }
}

static byte courier_pixel(byte x, byte y)
{
    if (y >= 7 && y < 12 && x >= 18 + (11 - y) && x < 36 - (11 - y))
        return y == 7 ? 0xb3 : x < 29 ? 0xb4 : 0xb5;

    if (x >= 9 && x < 48 - (y < 13 ? 13 - y : y - 13) * 2)
    {
        if (y == 11)
            return 0xb3;
        if (y == 12 || y == 13)
            return x > 34 ? 0xb6 : (x & 3) == 1 ? 0xb4 : 0xb2;
        if (y >= 14 && y <= 16)
            return y == 16 ? 0xb0 : 0xb1;
    }
    if (y >= 17 && y <= 19 && x >= 16 && x < 35)
        return y == 17 ? 0xb1 : (x & 7) == 0 ? 0xb5 : 0xb0;
    if (x < 9 && (y == 12 || y == 15))
        return x > 5 ? 0xb6 : x > 1 ? 0xb7 : 0;
    return 0;
}

static void draw_courier_tiles(void)
{
    volatile byte *tile = RAM8(ART_ADDRESS + (word)CRAFT_TILE * 64);
    for (byte row = 0; row < CRAFT_ROWS; ++row)
        for (byte column = 0; column < CRAFT_COLUMNS; ++column)
            for (byte y = 0; y < 8; ++y)
                for (byte x = 0; x < 8; ++x)
                    *tile++ = courier_pixel(column * 8 + x, row * 8 + y);
}

static void prepare_screen(volatile word *screen)
{
    volatile byte *attrs = RAM8(COLOR_LIST);
    for (byte row = 0; row < SCREEN_ROWS; ++row)
    {
        for (byte x = 0; x < SKY_COLUMNS; ++x)
        {
            byte tile = SKY_TILE + row;
            if (row < STAR_ROWS && ((7 * x + 3 * row) & 15) == 2)
                tile = STAR_TILE + row;
            if (row >= 3 && row < 7 && x >= 23 && x < 27)
                tile = MOON_TILE + (row - 3) * 4 + x - 23;
            screen[x] = ART_GLYPH + tile;
        }
        for (byte index = SKY_COLUMNS; index < ROW_ENTRIES; ++index)
            screen[index] = ART_GLYPH + EMPTY_TILE;
        for (byte i = 0; i < ROW_BYTES; ++i)
            attrs[i] = 0;
        attrs[FAR_GOTO * 2] = M65_TEXT_ATTR_GOTOX | GOTO_TRANSPARENT;
        attrs[NEAR_GOTO * 2] = M65_TEXT_ATTR_GOTOX | GOTO_TRANSPARENT;
        attrs[CRAFT_GOTO * 2] = M65_TEXT_ATTR_GOTOX | GOTO_TRANSPARENT;
        attrs[END_GOTO * 2] = M65_TEXT_ATTR_GOTOX | GOTO_TRANSPARENT;
        for (byte x = 1; x <= LAYER_COLUMNS; ++x)
        {
            attrs[(FAR_GOTO + x) * 2] = M65_TEXT_ATTR_NCM;
            attrs[(FAR_GOTO + x) * 2 + 1] = 0x40;
            attrs[(NEAR_GOTO + x) * 2] = M65_TEXT_ATTR_NCM;
            attrs[(NEAR_GOTO + x) * 2 + 1] = 0x60;
        }
        screen[CRAFT_GOTO] = 320;
        if (row >= CRAFT_ROW && row < CRAFT_ROW + CRAFT_ROWS)
        {
            word tile = ART_GLYPH + CRAFT_TILE + (word)(row - CRAFT_ROW) * CRAFT_COLUMNS;
            for (byte x = 0; x < CRAFT_COLUMNS; ++x)
                screen[CRAFT_GOTO + 1 + x] = tile + x;
        }
        screen[END_GOTO] = 320;
        screen += ROW_ENTRIES;
        attrs += ROW_BYTES;
    }
}

static void draw_layer(volatile word *screen, byte first_row, byte rows,
                       byte gotox, word first_tile, byte scrolled)
{
    byte tile = scrolled >> 4;
    byte fine = scrolled & 15;
    // GOTOX is a signed 10-bit position. A negative start puts the leading
    // tile partly outside the viewport. The extra tile covers the right edge.
    word x_start = (1024 - fine) & 1023;
    screen += (word)first_row * ROW_ENTRIES;
    for (byte row = 0; row < rows; ++row)
    {
        screen[gotox] = x_start;
        for (byte x = 0; x < LAYER_COLUMNS; ++x)
            screen[gotox + 1 + x] = ART_GLYPH + first_tile + ((tile + x) & (MAP_COLUMNS - 1));
        first_tile += MAP_COLUMNS;
        screen += ROW_ENTRIES;
    }
}

static void position_courier(volatile word *screen, byte phase)
{
    word x = 84 + (phase < 128 ? phase : 255 - phase);
    screen += CRAFT_ROW * ROW_ENTRIES;
    for (byte row = 0; row < CRAFT_ROWS; ++row)
    {
        screen[CRAFT_GOTO] = x;
        screen += ROW_ENTRIES;
    }
}

static void position_screen(word screen)
{
    // Both screens begin on a 256-byte boundary and share the same low
    // byte and memory bank. Flipping one register avoids a torn pointer.
    vic4.scrnptr_hi = screen >> 8;
}

int main(void)
{
    static const struct M65TextLayout layout = {
        SCREEN_A, 0, ROW_BYTES, 40, SCREEN_ROWS, M65_TEXT_CHR16 | M65_TEXT_FCLRHI
    };
    word destination = SCREEN_B;
    word frame = 0;
    bool paused = false;

    m65_take_machine();
    vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
    vic4_raster_ctrl_write(VIC4_CTRL1_ROWS25 | 3);
    vic4.ctrl2 = VIC4_CTRL2_COLS40;
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.xpos_hi = VIC4_XPOS_HI_DBLRR;
    vic4.spr_enable = 0;
    vic4.color_back = 0;
    vic4.color_border = 0;

    palette();
    for (byte i = 0; i < 64; ++i)
        RAM8(ART_ADDRESS)[i] = 0;
    draw_sky_tiles();
    draw_layer_tiles(false);
    draw_layer_tiles(true);
    draw_courier_tiles();

    prepare_screen(RAM16(SCREEN_A));
    upload_color_list();
    if (!dma_memory_copy(SCREEN_B, SCREEN_A, ROW_BYTES * SCREEN_ROWS)
        || !video_text_set(&layout))
    {
        vic4.color_border = 2;
        for (;;)
            ;
    }
    vic4.chr_count = ROW_ENTRIES;
    draw_layer(RAM16(SCREEN_A), FAR_ROW, FAR_ROWS, FAR_GOTO, FAR_TILE, 0);
    draw_layer(RAM16(SCREEN_A), NEAR_ROW, NEAR_ROWS, NEAR_GOTO, NEAR_TILE, 0);
    position_courier(RAM16(SCREEN_A), 0);
    vic4_raster_ctrl_write(VIC4_CTRL1_DISPLAY | VIC4_CTRL1_ROWS25 | 3);

    for (;;)
    {
        if (controls_key_read() == 32)
            paused = !paused;
        if (!paused)
        {
            ++frame;
            draw_layer(RAM16(destination), FAR_ROW, FAR_ROWS, FAR_GOTO, FAR_TILE, (byte)(frame >> 1));
            draw_layer(RAM16(destination), NEAR_ROW, NEAR_ROWS, NEAR_GOTO, NEAR_TILE, (byte)(frame << 1));
            position_courier(RAM16(destination), (byte)frame);
        }
        m65_raster_wait_frame();
        if (!paused)
        {
            video_palette_rgb(0xb7, 255, 75 + ((byte)frame & 15) * 9, 152);
            position_screen(destination);
            destination = destination == SCREEN_A ? SCREEN_B : SCREEN_A;
        }
    }
}
