// Mandelbrot Explorer for native MEGA65.
// An H640 FCM frame fits in two banks of Chip RAM at $40000-$5FFFF.
#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/raster.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x9000, , , {code, data, bss, heap, stack})

#define IMAGE 0x40000UL
#define SCREEN 0x9000
#define COLUMNS 80
#define ROWS 25
#define BAND_BYTES 5120
#define GLYPH_BASE ((word)(IMAGE / 64))
#define INSIDE_COLOR 17
#define FIRST_COLOR 32
#define ITERATION_LIMIT 28
#define MATH_INPUT_A ((volatile byte *)0xd770)
#define MATH_INPUT_B ((volatile byte *)0xd774)
#define MATH_PRODUCT ((volatile byte *)0xd778)

struct View
{
    int left;
    byte step;
};

static const struct View views[] = {
    {-9344, 22}, // whole set, approximately [-2.28, 1.15]
    {-6400,  7}, // period-two bulb
    {-5632,  3}, // antenna and smaller satellite bulbs
};
static const struct M65TextLayout layout = {
    SCREEN, 0, 160, COLUMNS, ROWS, M65_TEXT_CHR16 | M65_TEXT_FCLRHI
};
static byte top_band[BAND_BYTES];
static byte bottom_band[BAND_BYTES];
static word column_offset[COLUMNS];

static volatile byte view, bands_done, render_complete, cycling, palette_phase;

static void clear_color_ram(void)
{
    static struct {
        byte format, destination, megabyte, end;
        struct DMAJobF018B job;
    } job = {
        DMA_OPT_F018B, DMA_OPT_DST_MB, 0xff, DMA_OPT_END,
        {DMA_CMD_FILL, COLUMNS * ROWS * 2, 0, 0, 0, 8, 0, 0}
    };
    dmagic_start_enhanced((word)&job);
}

// Both operands are Q4.12 magnitudes and <= 2.0. The product is Q8.24.
// Only product bits 12..27 are needed to get back to Q4.12.
static __forceinline word multiply_q12(word a, word b)
{
    MATH_INPUT_A[0] = (byte)a;
    MATH_INPUT_A[1] = (byte)(a >> 8);
    MATH_INPUT_B[0] = (byte)b;
    MATH_INPUT_B[1] = (byte)(b >> 8);
    while (dmagic.math_busy & DMA_MATH_MULBUSY)
        ;
    return ((word)MATH_PRODUCT[3] << 12) | ((word)MATH_PRODUCT[2] << 4)
         | (MATH_PRODUCT[1] >> 4);
}

static byte escape_color(int cx, int cy)
{
    int x = 0, y = 0;
    for (byte steps = 0; steps < ITERATION_LIMIT; ++steps) {
        word ax = x < 0 ? (word)-x : (word)x;
        word ay = y < 0 ? (word)-y : (word)y;
        if (ax > 8192 || ay > 8192)
            return FIRST_COLOR + steps * 4;
        word xx = multiply_q12(ax, ax);
        word yy = multiply_q12(ay, ay);
        if (xx + yy > 16384)
            return FIRST_COLOR + steps * 4;
        int twice_xy = (int)(multiply_q12(ax, ay) << 1);
        y = ((x ^ y) < 0 ? -twice_xy : twice_xy) + cy;
        x = (int)xx - (int)yy + cx;
    }
    return INSIDE_COLOR;
}

static byte gradient(byte index)
{
    index &= 127;
    return index < 64 ? index * 4 : (127 - index) * 4;
}

static void palette(byte phase)
{
    for (byte i = 0; i < 128; ++i) {
        byte key = i + phase;
        video_palette_rgb(FIRST_COLOR + i, gradient(key + 45),
            gradient(key + 2), 36 + (gradient(key + 92) >> 1));
    }
}

static void graphics(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.ctrl2 = 0x08;
    vic4.rascmp_hi &= ~VIC4_RASCMP_HI_CHARY16;
    vic4.ctrl_c |= VIC4_CTRLC_VFAST;
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_text_set(&layout);
    video_palette_select(0, 0, 0, 0);
    video_palette_rgb(0, 7, 9, 21);
    video_palette_rgb(16, 20, 32, 63);
    video_palette_rgb(INSIDE_COLOR, 4, 7, 19);
    vic4.color_back = 0;
    vic4.color_border = 0;
    palette(0);
    clear_color_ram();

    volatile word *screen = (volatile word *)SCREEN;
    for (word i = 0; i < COLUMNS * ROWS; ++i)
        screen[i] = GLYPH_BASE + i;

    for (byte i = 0; i < COLUMNS; ++i)
        column_offset[i] = (word)i * 64;
    vic4.ctrl1 = 0x1b;
    MATH_INPUT_A[2] = 0;
    MATH_INPUT_A[3] = 0;
    MATH_INPUT_B[2] = 0;
    MATH_INPUT_B[3] = 0;
}

static bool choose_view(void)
{
    byte key = controls_key_read();
    if (key >= '1' && key <= '3' && view != key - '1') {
        view = key - '1';
        return true;
    }
    if (key == ' ')
        cycling = !cycling;
    return false;
}

static void render(void)
{
    byte step = views[view].step;
    int x_start = views[view].left;
    int y_start = -199 * (int)step;
    unsigned long top_address = IMAGE;
    unsigned long bottom_address = IMAGE + 24UL * BAND_BYTES;
    bands_done = 0;
    render_complete = 0;
    dma_memory_fill(IMAGE, 16, 25UL * BAND_BYTES);

    // Pair each scan line with its conjugate, at the opposite edge.
    // The FCM display samples both bands while the CPU calculates the next.
    for (byte band = 0; band < 13; ++band) {
        byte lines = band == 12 ? 4 : 8;
        for (byte row = 0; row < lines; ++row) {
            int x = x_start;
            for (byte column = 0; column < COLUMNS; ++column) {
                word offset = column_offset[column];
                byte *upper = top_band + offset + row * 8;
                byte *lower = (band == 12 ? top_band : bottom_band) + offset + (7 - row) * 8;
                for (byte pixel = 0; pixel < 8; ++pixel) {
                    byte color = escape_color(x, y_start);
                    upper[pixel] = color;
                    lower[pixel] = color;
                    x += step;
                }
            }
            y_start += 2 * step;
        }
        dma_memory_copy(top_address, (word)top_band, BAND_BYTES);
        if (band != 12)
            dma_memory_copy(bottom_address, (word)bottom_band, BAND_BYTES);
        top_address += BAND_BYTES;
        bottom_address -= BAND_BYTES;
        bands_done = band + 1;
        if (choose_view())
            return;
    }
    render_complete = 1;
}

int main(void)
{
    graphics();
    for (;;) {
        render();
        byte pace = 0;
        while (render_complete && !choose_view()) {
            m65_raster_wait_frame();
            if (cycling && ++pace == 4) {
                pace = 0;
                palette(++palette_phase);
            }
        }
    }
}
