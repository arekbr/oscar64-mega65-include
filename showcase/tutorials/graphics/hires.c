#include <mega65/dma_memory.h>
#include <mega65/scrolling.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

// Code and the Oscar64 C stack stop before the 8 KiB screen buffer.
#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(512)

#define SCREEN ((volatile word *)0x4000)
#define COLOR_COPY ((volatile word *)0x6000)
#define CHARSET ((volatile byte *)0x8000)
#define COLUMNS 80
#define ROWS 50
#define PITCH (COLUMNS * 2)
#define PLOT_X 3
#define PLOT_Y 10
#define PLOT_COLUMNS 52
#define PLOT_ROWS 32
#define PLOT_PIXELS (PLOT_COLUMNS * 8)
#define PLOT_GLYPH 256

enum { INK = 1, FAINT = 2, GRID = 3, TRACE = 4, BORDER = 5, AMBER = 6 };

static const byte crest[32] = {
    0, 5, 10, 15, 20, 25, 30, 34, 38, 42, 45, 48, 50, 52, 53, 54,
    54, 53, 52, 50, 48, 45, 42, 38, 34, 30, 25, 20, 15, 10, 5, 0
};

static const byte horizontal_line[8] = {0, 0, 0, 0xff, 0, 0, 0, 0};
static const byte vertical_line[8] = {0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10};

// F018B targets physical $FF80000 directly. The CPU window at $D800
// cannot cover the full 8,000 byte CHR16 Color RAM image.
static struct ColorTransfer {
    volatile byte format, destination_option, destination_mb, end_options;
    struct DMAJobF018B job;
} colors = {
    DMA_OPT_F018B, DMA_OPT_DST_MB, 0xff, DMA_OPT_END,
    {DMA_CMD_COPY, PITCH * ROWS, 0x6000, 0, 0, 8, DMA_SUB_DST_LINEAR, 0}
};

static void put_cell(byte x, byte y, word glyph, byte ink)
{
    word cell = (word)y * COLUMNS + x;
    SCREEN[cell] = glyph;
    COLOR_COPY[cell] = (word)ink << 8;
}

static void label(byte x, byte y, const char *line, byte ink)
{
    while (*line) {
        byte code = *line++;
        if (code >= 'A' && code <= 'Z')
            code -= 'A' - 1;
        put_cell(x++, y, code, ink);
    }
}

static void plot(word x, byte y)
{
    byte column = (byte)(x >> 3);
    byte row = y >> 3;
    word glyph = PLOT_GLYPH + (word)row * PLOT_COLUMNS + column;
    CHARSET[glyph * 8 + (y & 7)] |= 0x80 >> (x & 7);
    COLOR_COPY[(word)(PLOT_Y + row) * COLUMNS + PLOT_X + column] = TRACE << 8;
}

static byte height_at(word pixel)
{
    byte phase = (byte)pixel;
    byte rise = crest[phase & 31];
    byte ripple = crest[(phase >> 1) & 31] >> 2;
    return (phase & 32) ? 128 + rise + ripple : 128 - rise + ripple;
}

static void draw_plot(void)
{
    word glyph = PLOT_GLYPH;
    for (byte row = 0; row < PLOT_ROWS; ++row) {
        for (byte column = 0; column < PLOT_COLUMNS; ++column) {
            for (byte y = 0; y < 8; ++y) {
                byte trace_row = ((row & 3) == 0 && y == 0) ? 0x88 : 0;
                if ((column & 3) == 0 && (y & 3) == 0)
                    trace_row |= 0x80;
                CHARSET[glyph * 8 + y] = trace_row;
            }
            put_cell(PLOT_X + column, PLOT_Y + row, glyph++, GRID);
        }
    }

    byte previous = height_at(0);
    for (word x = 0; x < PLOT_PIXELS; ++x) {
        byte y = height_at(x);
        for (;;) {
            plot(x, previous);
            if (previous == y)
                break;
            if (previous < y)
                ++previous;
            else
                --previous;
        }
    }
}

static void draw_page(void)
{
    for (word cell = 0; cell < COLUMNS * ROWS; ++cell) {
        SCREEN[cell] = 32;
        COLOR_COPY[cell] = INK << 8;
    }
    for (byte line = 0; line < 8; ++line) {
        CHARSET[254 * 8 + line] = horizontal_line[line];
        CHARSET[255 * 8 + line] = vertical_line[line];
    }

    for (byte column = 2; column < 78; ++column) {
        put_cell(column, 5, 254, TRACE);
        put_cell(column, 45, 254, GRID);
    }
    for (byte row = 8; row < 44; ++row)
        put_cell(57, row, 255, GRID);

    label(3, 2, "VIC-IV SIGNAL ANALYSER", INK);
    label(55, 2, "640 X 400 / H640 V400", TRACE);
    label(3, 7, "PER-PIXEL WAVEFORM", AMBER);
    label(60, 8, "RASTER GEOMETRY", AMBER);
    label(60, 12, "80 X 50 CELLS", INK);
    label(60, 14, "8 X 8 EACH", INK);
    label(60, 18, "160 BYTE STRIDE", FAINT);
    label(60, 20, "8000 COLOR BYTES", FAINT);
    label(60, 26, "GRAPH AREA", AMBER);
    label(60, 30, "416 X 256 PX", INK);
    label(60, 32, "1664 TILE IDS", INK);
    label(60, 38, "1 PX TRACE", TRACE);
    label(3, 47, "THE WAVE IS PLOTTED INTO GLYPHS. VIC-IV FETCHES THE CELLS.", FAINT);
    label(72, 49, "ROW 50", AMBER);
    draw_plot();
}

int main(void)
{
    // Establish the ABI and a standard viewport before programming V400.
    m65_take_machine();
    vic4.ctrl1 = 0x0b;
    vic4.spr_enable = 0;
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    dma_memory_copy_rom(0x8000, 0x2d000UL, 2048);
    draw_page();
    dmagic_start_enhanced((word)&colors);

    const struct M65TextLayout layout = {0x4000, 0, PITCH, COLUMNS, 25, M65_TEXT_CHR16};
    video_text_set(&layout);
    video_charset_set(0x8000);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);

    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_palette_select(0, 0, 0, 0);
    video_palette_rgb(0, 8, 14, 25);
    video_palette_rgb(INK, 222, 237, 247);
    video_palette_rgb(FAINT, 137, 161, 185);
    video_palette_rgb(GRID, 42, 81, 115);
    video_palette_rgb(TRACE, 68, 250, 208);
    video_palette_rgb(BORDER, 12, 31, 51);
    video_palette_rgb(AMBER, 250, 185, 87);
    vic4.color_back = 0;
    vic4.color_border = BORDER;

    // video_text_set configures V200. Extend the fetched height to 50
    // rows and double the vertical resolution with HOTREG held off.
    vic4.ctrl_b |= VIC3_CTRLB_V400;
    vic4.chr_yscale = 1;
    vic4.disp_rows = ROWS - 1;
    vic4.ctrl1 = 0x1b;
    for (;;)
        ;
}
