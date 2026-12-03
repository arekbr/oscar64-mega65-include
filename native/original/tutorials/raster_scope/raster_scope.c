#include <mega65/dma_memory.h>
#include <mega65/raster.h>
#include <mega65/scrolling.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(256)

#define COLUMNS 40
#define ROWS 25
#define SCREEN ((volatile word *)0x4000)
#define COLOR ((volatile word *)0xd800)
#define CHARSET ((volatile byte *)0x4800)
#define DOT 255
#define POINTS 32
#define SAMPLE_STEP 20
#define PLOT_X 5
#define PLOT_BOTTOM 19
#define LINES_PER_ROW 48

enum { INK = 1, GRID = 2, LOGICAL = 3, PHYSICAL = 4, BOTH = 5 };

struct RasterSample {
    word physical;
    word logical;
};

static struct RasterSample samples[POINTS];
static byte sample_count;
static word logical_max, physical_max;

static void measure_frame(void)
{
    // Begin at a physical frame boundary and stop at the following wrap.
    word previous = m65_raster_physical_line();
    word line = m65_raster_physical_line();
    while (line >= previous) {
        previous = line;
        line = m65_raster_physical_line();
    }

    word target = 0;
    previous = line;
    for (;;) {
        word before = m65_raster_physical_line();
        word logical = m65_raster_line();
        word physical = m65_raster_physical_line();
        if (physical < previous || physical < before)
            break;

        if (physical > physical_max)
            physical_max = physical;
        if (logical > logical_max)
            logical_max = logical;

        // A matched pair belongs to the same physical raster line.
        if (before == physical && physical >= target && sample_count < POINTS) {
            samples[sample_count].physical = physical;
            samples[sample_count].logical = logical;
            ++sample_count;
            target += SAMPLE_STEP;
        }

        previous = physical;
    }
}

static void cell(byte x, byte y, byte glyph, byte ink)
{
    word index = (word)y * COLUMNS + x;
    SCREEN[index] = glyph;
    COLOR[index] = (word)ink << 8;
}

static void label(byte x, byte y, const char *text, byte ink)
{
    while (*text) {
        byte glyph = *text++;
        if (glyph >= 'A' && glyph <= 'Z')
            glyph -= 'A' - 1;
        cell(x++, y, glyph, ink);
    }
}

static void line_count(byte x, byte y, word count, byte ink)
{
    cell(x, y, '0' + count / 100, ink);
    cell(x + 1, y, '0' + count / 10 % 10, ink);
    cell(x + 2, y, '0' + count % 10, ink);
}

static void draw_chart(void)
{
    for (word i = 0; i < COLUMNS * ROWS; ++i) {
        SCREEN[i] = ' ';
        COLOR[i] = INK << 8;
    }

    label(1, 1, "VIC-IV RASTER SCOPE", INK);
    label(1, 3, "VIC-II LOGICAL", LOGICAL);
    line_count(16, 3, logical_max + 1, LOGICAL);
    label(21, 3, "VIC-IV PHYSICAL", PHYSICAL);
    line_count(37, 3, physical_max + 1, PHYSICAL);
    label(1, 5, "COUNTER VALUE", INK);

    for (byte i = 0; i < 4; ++i) {
        byte row = PLOT_BOTTOM - i * 4;
        line_count(1, row, (word)i * 4 * LINES_PER_ROW, GRID);
        for (byte x = 0; x < POINTS; ++x)
            cell(PLOT_X + x, row, '-', GRID);
    }

    for (byte i = 0; i < sample_count; ++i) {
        byte logical_row = PLOT_BOTTOM - samples[i].logical / LINES_PER_ROW;
        byte physical_row = PLOT_BOTTOM - samples[i].physical / LINES_PER_ROW;
        if (logical_row == physical_row)
            cell(PLOT_X + i, logical_row, DOT, BOTH);
        else {
            cell(PLOT_X + i, logical_row, DOT, LOGICAL);
            cell(PLOT_X + i, physical_row, DOT, PHYSICAL);
        }
    }

    label(5, 21, "0", GRID);
    label(34, 21, "620", GRID);
    label(1, 23, "ONE SAMPLE EVERY 20 PHYSICAL LINES", INK);
}

int main(void)
{
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.ctrl2 = 0x08;
    vic4.spr_enable = 0;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    measure_frame();

    dma_memory_copy_rom((word)CHARSET, 0x2d000UL, 2048);
    for (byte y = 0; y < 8; ++y)
        CHARSET[(word)DOT * 8 + y] = 0xff;

    // 40 columns times 25 rows times two bytes fits in the 2 KiB CPU window.
    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
    draw_chart();
    vic4.ctrl_a &= (byte)~VIC3_CTRLA_CRAM2K;

    const struct M65TextLayout layout = {0x4000, 0, COLUMNS * 2, COLUMNS, ROWS, M65_TEXT_CHR16};
    video_text_set(&layout);
    video_charset_set((word)CHARSET);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);

    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_palette_select(0, 0, 0, 0);
    video_palette_rgb(0, 8, 14, 26);
    video_palette_rgb(INK, 215, 232, 249);
    video_palette_rgb(GRID, 104, 131, 160);
    video_palette_rgb(LOGICAL, 246, 165, 44);
    video_palette_rgb(PHYSICAL, 48, 203, 236);
    video_palette_rgb(BOTH, 255, 246, 222);
    vic4.color_back = 0;
    vic4.color_border = 0;
    vic4.ctrl1 = 0x1b;
    for (;;)
        ;
}
