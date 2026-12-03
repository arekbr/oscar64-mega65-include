#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/hyppo.h>
#include <mega65/raster.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#define COLUMNS 40
#define ART_ROWS 22
#define ROWS 25
#define ART_BYTES (COLUMNS * ART_ROWS * 64U)
#define SCREEN_A ((volatile word *)0x4000)
#define SCREEN_B ((volatile word *)0x4800)
#define FONT 0x5000
#define FILENAME ((volatile byte *)0x5800)
#define STAGING ((byte *)0x6000)
#define PIXELS_A 0x40000UL
#define PIXELS_B 0x50000UL
#define HEADER 8
#define STATUS_BAD_ASSET 0x200
#define STATUS_BAD_DMA 0x201

#pragma region(main, 0x2080, 0x4000, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#pragma stacksize(256)

static bool front_b;
static volatile byte gallery_ready, gallery_image, gallery_reads;
static volatile word gallery_error;
static const word part_bytes[] = {17920, 17920, 20480};
static const struct M65TextLayout layout = {
    (word)SCREEN_A, 0, COLUMNS * 2, COLUMNS, ROWS, M65_TEXT_CHR16 | M65_TEXT_FCLRHI
};

static void text_line(volatile word *screen, byte row, const char *text)
{
    volatile word *cell = screen + (word)row * COLUMNS;
    for (byte x = 0; x < COLUMNS; ++x)
    {
        byte ch = *text;
        if (ch)
            ++text;
        else
            ch = ' ';
        cell[x] = ch >= 'A' && ch <= 'Z' ? ch - '@' : ch;
    }
}

static void footer(const char *message)
{
    text_line(SCREEN_A, 24, message);
    text_line(SCREEN_B, 24, message);
}

static void prepare_screen(volatile word *screen, word glyph)
{
    for (word i = 0; i < COLUMNS * ART_ROWS; ++i)
        screen[i] = glyph++;
    text_line(screen, 22, "SD GALLERY           HYPPO  FAT32  DMA");
    text_line(screen, 23, "1  DUSK ORBIT    2  DEEP REEF");
}

static void make_palette(void)
{
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    video_palette_select(0, 0, 0, 0);
    video_palette_rgb(0, 5, 11, 24);
    video_palette_rgb(1, 202, 241, 252);
    for (byte i = 0; i < 32; ++i)
    {
        video_palette_rgb(0x20 + i, 6 + i, 12 + i, 25 + i * 4);
        video_palette_rgb(0x40 + i, 28 + i * 7, 13 + i * 5, 32 + i * 4);
        video_palette_rgb(0x60 + i, 8 + i, 32 + i * 7, 42 + i * 6);
        video_palette_rgb(0x80 + i, 25 + i * 6, 12 + i * 4, 49 + i * 6);
        video_palette_rgb(0xa0 + i, 33 + i * 7, 29 + i * 7, 34 + i * 7);
        video_palette_rgb(0xc0 + i, 8 + i * 3, 25 + i * 4, 43 + i * 6);
        video_palette_rgb(0xe0 + i, 48 + i * 6, 12 + i * 3, 51 + i * 4);
    }
}

static void select_filename(byte asset, byte part)
{
    // Use fixed ASCII bytes for FAT 8.3 names independently of source encoding.
    static const byte bases[2][4] = { {65, 85, 82, 65}, {82, 69, 69, 70} };
    for (byte i = 0; i < 4; ++i)
        FILENAME[i] = bases[asset][i];
    FILENAME[4] = 48 + part;
    FILENAME[5] = 46;
    FILENAME[6] = 70;
    FILENAME[7] = 67;
    FILENAME[8] = 77;
    FILENAME[9] = 0;
}

static bool valid_strip(byte asset, byte part, word bytes)
{
    // SDF1 magic, asset index, part index, little-endian 16-bit byte sum.
    if (STAGING[0] != 83 || STAGING[1] != 68 || STAGING[2] != 70 || STAGING[3] != 49
        || STAGING[4] != asset || STAGING[5] != part)
        return false;
    word sum = 0;
    const byte *src = STAGING + HEADER;
    for (word left = bytes; left; --left)
        sum += *src++;
    return (byte)sum == STAGING[6] && (byte)(sum >> 8) == STAGING[7];
}

static void load_image(byte asset)
{
    unsigned long target = front_b ? PIXELS_A : PIXELS_B;
    footer("READING SD...");

    for (byte part = 0; part < 3; ++part)
    {
        select_filename(asset, part);
        word expected = part_bytes[part];
        word received;
        word error = m65_hyppo_read_file((const byte *)FILENAME, STAGING, expected + HEADER, &received);
        if (error || received != expected + HEADER || !valid_strip(asset, part, expected))
        {
            gallery_error = error ? error : STATUS_BAD_ASSET;
            footer(error == M65_HYPPO_NOT_FOUND ? "FILE MISSING - COPY .FCM FILES TO SD"
                    : error && error != M65_HYPPO_CAPACITY ? "SD READ ERROR - IMAGE KEPT"
                    : "INVALID ASSET - IMAGE KEPT");
            return;
        }

        if (!dma_memory_copy(target, (word)STAGING + HEADER, expected))
        {
            gallery_error = STATUS_BAD_DMA;
            footer("DMA ERROR - IMAGE KEPT");
            return;
        }
        target += expected;
    }

    // Only the hidden framebuffer was modified. A bad final strip leaves
    // the displayed image intact. Change its screen list on a fresh frame.
    m65_raster_wait_frame();
    front_b = !front_b;
    vic4.scrnptr_hi = front_b ? ((word)SCREEN_B >> 8) : ((word)SCREEN_A >> 8);
    gallery_image = asset + 1;
    gallery_reads++;
    gallery_error = 0;
    footer(asset ? "DEEP REEF  /  56320 BYTES FROM SD"
                 : "DUSK ORBIT /  56320 BYTES FROM SD");
}

int main(void)
{
    m65_take_machine();
    vic4.sidebdr_hi &= ~VIC4_SIDEBDR_HI_HOTREG;
    vic4_raster_ctrl_write(VIC4_CTRL1_ROWS25 | 3);
    vic4.ctrl_c = VIC4_CTRLC_VFAST;
    vic4.ctrl2 = VIC4_CTRL2_COLS40;
    vic4.spr_enable = 0;
    vic4.color_back = 0;
    vic4.color_border = 0;
    make_palette();

    prepare_screen(SCREEN_A, PIXELS_A / 64);
    prepare_screen(SCREEN_B, PIXELS_B / 64);
    dma_memory_fill(PIXELS_A, 0, ART_BYTES);
    dma_memory_copy_rom(FONT, 0x2d000, 2048);
    video_charset_set(FONT);
    video_text_set(&layout);
    vic4.ctrl_a |= VIC3_CTRLA_CRAM2K;
    volatile byte *colors = (volatile byte *)0xd800;
    for (word i = 0; i < ROWS * COLUMNS; ++i)
    {
        colors[2 * i] = 0;
        colors[2 * i + 1] = i >= ART_ROWS * COLUMNS ? 1 : 0;
    }
    vic4.ctrl_a &= ~VIC3_CTRLA_CRAM2K;
    vic4_raster_ctrl_write(VIC4_CTRL1_DISPLAY | VIC4_CTRL1_ROWS25 | 3);

    load_image(0);
    gallery_ready = 1;
    for (;;)
    {
        m65_raster_wait_frame();
        byte key = controls_key_read();
        if (key == '1' || key == '2')
            load_image(key - '1');
    }
}
