#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/raster.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#define WIDTH          320
#define HEIGHT         200
#define TILE_COLUMNS   (WIDTH / 8)
#define TILE_ROWS      (HEIGHT / 8)
#define FRAME_BYTES    64000UL
#define CACHE_FRAMES   16
#define CACHE_START    (DMA_MEMORY_ATTIC_START + 0xF8000UL)
#define SCREEN_A       0x4800
#define SCREEN_B       0x5000
#define STRIP          0x5800
#define PIXELS_A       0x40000UL
#define PIXELS_B       0x50000UL

#pragma region(main, 0x2080, 0x4800, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(256)

static const byte wave[64] = {
    16,18,19,21,22,24,25,26,27,28,29,30,31,31,32,32,
    32,32,32,31,31,30,29,28,27,26,25,24,22,21,19,18,
    16,14,13,11,10,8,7,6,5,4,3,2,1,1,0,0,
    0,0,0,1,1,2,3,4,5,6,7,8,10,11,13,14
};

// Precompute column parameters once per frame. A pixel then uses byte
// arithmetic to evaluate two light curtains, a reflection and the shore.
static byte curtain_x[WIDTH];
static byte curtain_y[WIDTH];
static byte curtain_span[WIDTH];
static byte shimmer[WIDTH];
static byte shoreline[WIDTH];

static void make_palette(void)
{
    video_palette_select(1, 1, 0, 0);
    video_palette_rgb(0, 8, 8, 20);
    video_palette_rgb(1, 229, 244, 249);
    video_palette_rgb(2, 103, 146, 192);
    video_palette_rgb(3, 174, 218, 223);
    video_palette_rgb(4, 17, 16, 36);
    video_palette_rgb(5, 23, 21, 42);
    video_palette_rgb(6, 32, 30, 55);
    for (byte i = 0; i < 32; ++i)
    {
        video_palette_rgb(0x20 + i, 8 + i, 9 + i, 27 + i * 2);
        video_palette_rgb(0x40 + i, 13 + i * 3, 55 + i * 6, 80 + i * 5);
        video_palette_rgb(0x60 + i, 24 + i * 5, 22 + i * 4, 64 + i * 5);
        video_palette_rgb(0x80 + i, 8 + i, 29 + i * 3, 45 + i * 4);
    }
}

static void prepare_columns(byte phase)
{
    for (word x = 0; x < WIDTH; ++x)
    {
        byte slow = x >> 3;
        byte mid = x >> 2;
        byte fast = x >> 1;
        curtain_x[x] = 86 + wave[(phase + mid) & 63]
            + (wave[((phase << 1) - fast) & 63] >> 2);
        curtain_y[x] = 62 + wave[(slow + 64 - phase) & 63];
        curtain_span[x] = 22 + wave[(mid - phase + 12) & 63];
        shimmer[x] = (wave[(fast + phase) & 63] + wave[(x - phase + 7) & 63]) >> 2;
        shoreline[x] = 132 + (wave[(slow + 11) & 63] >> 1) + (wave[(mid + 16) & 63] >> 3);
    }
}

static byte aurora_pixel(word x, byte y, bool star)
{
    if (y >= 151)
    {
        // The water uses a reflected sample of the primary curtain with a
        // small, naturally periodic horizontal offset for distant ripples.
        word ripple = x + ((y & 7) ^ 3);
        if (ripple >= WIDTH)
            ripple -= WIDTH;
        word reflected = 275 - y;
        byte color = (199 - y) >> 3;
        if (reflected < curtain_x[ripple] && reflected + 17 >= curtain_x[ripple])
            color += ((17 + reflected - curtain_x[ripple]) >> 1) + (shimmer[ripple] >> 2);
        if (y < 154 && ((x + y) & 63) < 53)
            color += 4;
        return 0x80 + color;
    }
    if (y >= shoreline[x])
        return y == shoreline[x] ? 6 : ((x >> 3) & 1) && y - shoreline[x] < 4 ? 5 : 4;

    byte primary = curtain_x[x];
    byte span = curtain_span[x];
    if (y < primary && y + span >= primary)
    {
        byte bright = ((y + span - primary) >> 1) + shimmer[x];
        return 0x40 + (bright > 31 ? 31 : bright);
    }
    byte secondary = curtain_y[x];
    if (y < secondary && y + 20 >= secondary)
        return 0x60 + ((y + 20 - secondary) >> 1) + shimmer[x];
    if (star)
        return (y & 1) ? 2 : 3;
    return 0x20 + (y >> 3);
}

static bool cache_frames(void)
{
    unsigned long target = CACHE_START;
    for (byte frame = 0; frame < CACHE_FRAMES; ++frame)
    {
        vic4.color_border = 0x20 + frame;
        prepare_columns(frame * 4);
        word stars = 0xa53d;
        for (byte row = 0; row < TILE_ROWS; ++row)
        {
            volatile byte *out = (volatile byte *)STRIP;
            for (byte tile = 0; tile < TILE_COLUMNS; ++tile)
            {
                word left = (word)tile * 8;
                // Same LFSR seed per frame gives an irregular static sky.
                stars = (stars >> 1) ^ ((stars & 1) ? 0xb400 : 0);
                byte star = (stars & 0x700) == 0x200 ? (byte)stars & 63 : 0xff;
                for (byte dy = 0; dy < 8; ++dy)
                {
                    byte y = row * 8 + dy;
                    for (byte dx = 0; dx < 8; ++dx)
                        *out++ = aurora_pixel(left + dx, y, star == (dy * 8 + dx));
                }
            }
            if (!dma_memory_copy(target, STRIP, TILE_COLUMNS * 64))
                return false;
            target += TILE_COLUMNS * 64;
        }
    }
    return true;
}

static void prepare_screen(volatile word *screen, word glyph)
{
    for (word i = 0; i < TILE_COLUMNS * TILE_ROWS; ++i)
        *screen++ = glyph++;
}

static bool show_first_frame(void)
{
    static const struct M65TextLayout layout = {
        SCREEN_A, 0, TILE_COLUMNS * 2, TILE_COLUMNS, TILE_ROWS,
        M65_TEXT_CHR16 | M65_TEXT_FCLRHI
    };

    prepare_screen((volatile word *)SCREEN_A, PIXELS_A / 64);
    prepare_screen((volatile word *)SCREEN_B, PIXELS_B / 64);
    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
    for (word i = 0; i < 2 * TILE_COLUMNS * TILE_ROWS; ++i)
        ((volatile byte *)0xd800)[i] = 0;
    vic4.ctrl_a &= ~VIC3_CTRLA_CRAM2K;

    if (!video_text_set(&layout) || !dma_memory_copy(PIXELS_A, CACHE_START, FRAME_BYTES))
        return false;
    vic4.color_border = 0;
    vic4_raster_ctrl_write(VIC4_CTRL1_DISPLAY | VIC4_CTRL1_ROWS25 | 3);
    return true;
}

static void stop_with_color(byte color)
{
    vic4.color_border = color;
    for (;;)
        ;
}

int main(void)
{
    unsigned long cached = CACHE_START;
    byte current = 0;
    byte delay = 0;
    bool front_a = true;
    bool paused = false;

    m65_take_machine();
    vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
    vic4_raster_ctrl_write(VIC4_CTRL1_ROWS25 | 3);
    vic4.ctrl2 = VIC4_CTRL2_COLS40;
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.spr_enable = 0;
    vic4.color_back = 0;
    make_palette();

    // A read-back from two distant locations detects a missing or
    // permanently open-bus Attic RAM before spending time making frames.
    ((volatile byte *)STRIP)[0] = 0x53;
    ((volatile byte *)STRIP)[1] = 0x71;
    if (!dma_memory_copy(CACHE_START, STRIP, 1)
        || !dma_memory_copy(CACHE_START + FRAME_BYTES * (CACHE_FRAMES - 1), STRIP + 1, 1))
        stop_with_color(0x7f);
    ((volatile byte *)STRIP)[0] = 0;
    ((volatile byte *)STRIP)[1] = 0;
    if (!dma_memory_copy(STRIP, CACHE_START, 1)
        || !dma_memory_copy(STRIP + 1, CACHE_START + FRAME_BYTES * (CACHE_FRAMES - 1), 1)
        || ((volatile byte *)STRIP)[0] != 0x53 || ((volatile byte *)STRIP)[1] != 0x71)
        stop_with_color(0x7f);
    if (!cache_frames() || !show_first_frame())
        stop_with_color(0x7f);

    for (;;)
    {
        m65_raster_wait_frame();
        if (controls_key_read() == 32)
            paused = !paused;
        if (paused || ++delay < 4)
            continue;
        delay = 0;
        cached += FRAME_BYTES;
        if (++current == CACHE_FRAMES)
        {
            current = 0;
            cached = CACHE_START;
        }

        // Copy the next frame from Attic into the hidden Chip RAM page.
        // VIC-IV never reads the Attic staging area directly.
        if (!dma_memory_copy(front_a ? PIXELS_B : PIXELS_A, cached, FRAME_BYTES))
            stop_with_color(0x7f);
        m65_raster_wait_frame();
        vic4.scrnptr_hi = front_a ? SCREEN_B >> 8 : SCREEN_A >> 8;
        front_a = !front_a;
    }
}
