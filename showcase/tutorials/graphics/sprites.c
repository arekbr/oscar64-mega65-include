#include <mega65/raster_schedule.h>
#include <mega65/scrolling.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(512)

#define SCREEN ((volatile byte *)0x4000)
#define COLOR ((volatile byte *)0xd800)
#define POINTERS ((volatile byte *)0x5000)
#define IMAGE_ADDRESS 0x6000
#define IMAGE ((volatile byte *)IMAGE_ADDRESS)
#define COLUMNS 40
#define ROWS 25
#define SPRITE_HEIGHT 28

static const byte hue[8][3] = {
    {255,110, 93}, {255,196, 74}, {201,247, 91}, { 81,245,162},
    { 69,227,255}, {111,145,255}, {192,137,255}, {255,127,201}
};

static const struct M65RasterWrite dusk[] = {{ &vic4.color_back, 0 }};
static const struct M65RasterWrite stripe1[] = {{ &vic4.color_back, 2 }};
static const struct M65RasterWrite stripe2[] = {{ &vic4.color_back, 3 }};
static const struct M65RasterWrite stripe3[] = {{ &vic4.color_back, 4 }};
static const struct M65RasterWrite stripe4[] = {{ &vic4.color_back, 5 }};
static const struct M65RasterEvent bands[] = {
    {  8, dusk, 1 },
    { 88, stripe1, 1 },
    {124, stripe2, 1 },
    {160, stripe3, 1 },
    {196, stripe4, 1 },
    {224, dusk, 1 }
};

static void label(byte x, byte y, const char *line, byte color)
{
    word cell = (word)y * COLUMNS + x;
    while (*line) {
        byte screen_code = *line++;
        if (screen_code >= 'A' && screen_code <= 'Z')
            screen_code -= 'A' - 1;
        SCREEN[cell] = screen_code;
        COLOR[cell++] = color;
    }
}

static byte sprite_pixel(byte x, byte y)
{
    // Transparent corners surround an original, polished probe body.
    // The bright window and bearings use different palette shades.
    byte dx = x > 7 ? x - 8 : 7 - x;
    byte dy = y > 13 ? y - 14 : 13 - y;
    word radius = dx * dx * 3 + dy * dy;
    if (radius > 155)
        return 0;
    if (radius > 144)
        return 1;
    if (radius > 131)
        return 2;
    if (dy < 4 && dx < 3)
        return (y & 1) ? 15 : 12;
    if (dy == 4 && dx < 3)
        return 8;
    if (dx > 4)
        return dy < 6 ? 9 : 4;
    if (y < 12)
        return 14 - dx;
    return 7 - dx;
}

static void make_image(void)
{
    // Each byte holds two pixels, starting with the high nibble.
    // 16 pixels at four bits each take exactly 8 bytes per row.
    for (byte y = 0; y < SPRITE_HEIGHT; ++y) {
        for (byte x = 0; x < 16; x += 2)
            IMAGE[(word)y * 8 + (x >> 1)] =
                (sprite_pixel(x, y) << 4) | sprite_pixel(x + 1, y);
    }
}

static void load_palettes(void)
{
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_palette_select(1, 1, 3, 1);
    video_palette_rgb(0,  8, 14,  24);
    video_palette_rgb(1, 227, 234, 244);
    video_palette_rgb(2, 14, 27,  43);
    video_palette_rgb(3, 22, 38,  60);
    video_palette_rgb(4, 28, 54,  68);
    video_palette_rgb(5, 38, 68,  80);
    video_palette_rgb(6, 82, 231, 210);
    video_palette_rgb(7, 248, 197, 114);

    video_palette_select(3, 1, 3, 1);
    for (byte sprite = 0; sprite < 8; ++sprite) {
        for (byte shade = 1; shade < 16; ++shade) {
            byte index = (sprite << 4) | shade;
            video_palette_rgb(index,
                ((word)hue[sprite][0] * shade) >> 4,
                ((word)hue[sprite][1] * shade) >> 4,
                ((word)hue[sprite][2] * shade) >> 4);
        }
    }
}

static void place_probes(byte frame)
{
    for (byte sprite = 0; sprite < 8; ++sprite) {
        byte phase = (frame + sprite * 9) & 63;
        if (phase >= 32)
            phase = 63 - phase;
        m65_sprite_move(sprite, 42 + (word)sprite * 38,
            91 + (phase << 1) + ((sprite & 1) << 4));
    }
}

int main(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    m65_sprite_standard();
    for (word i = 0; i < COLUMNS * ROWS; ++i) {
        SCREEN[i] = 32;
        COLOR[i] = 1;
    }
    label(3, 1, "VIC-IV / ORBITAL PROBES", 6);
    label(3, 3, "8 SPRITES   15 SHADES EACH", 1);
    label(3, 21, "16 X 28 PX    4 BITS / PIXEL", 7);
    label(3, 23, "RASTER BANDS / SEPARATE PALETTES", 1);

    const struct M65TextLayout layout = {0x4000, 0, COLUMNS, COLUMNS, ROWS, 0};
    video_text_set(&layout);
    video_charset_set(0x2d000UL);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);
    load_palettes();

    make_image();
    video_sprite_table16_set(0x5000);
    for (byte sprite = 0; sprite < 8; ++sprite) {
        video_sprite_pointer_write(POINTERS, sprite, IMAGE_ADDRESS);
        vic4.spr_color[sprite] = 0;
    }

    // One bit per sprite selects 4-bit pixels, 8 bytes per raster row,
    // and the shared extended height. All pointers refer to one image.
    vic4.spr16_en = 0xff;
    vic4.spr_x64_en = 0xff;
    vic4.spr_hgt_en = 0xff;
    vic4.spr_hgt = SPRITE_HEIGHT;
    place_probes(0);
    vic4.color_border = 0;
    vic4.color_back = 0;
    vic4.ctrl1 = 0x1b;
    vic4.spr_enable = 0xff;

    if (!m65_raster_schedule_start(bands, sizeof(bands) / sizeof(*bands)))
        for (;;)
            ;

    // Start the IRQ only after its complete list and sprite state are ready.
    __asm { cli }
    byte frame = m65_raster_schedule_frame();
    for (;;) {
        byte completed = m65_raster_schedule_frame();
        if (completed != frame) {
            frame = completed;
            place_probes(frame);
        }
    }
}
