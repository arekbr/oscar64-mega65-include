#ifndef MEGA65_TUTORIAL_NATIVE_H
#define MEGA65_TUTORIAL_NATIVE_H

#include <mega65/controls.h>
#include <mega65/dma_memory.h>
#include <mega65/io.h>
#include <mega65/raster.h>
#include <mega65/scrolling.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/video.h>
#include <string.h>

#ifndef LESSON_CUSTOM_LAYOUT
#pragma region(main, 0x2080, 0xa000, , , {code, data, bss, heap, stack})
#endif

#define LESSON_SCREEN 0xc000
#define LESSON_COLOR 0xd800
#define LESSON_FONT 0xc800
#define LESSON_ROM_FONT 0x2d000UL
#define LESSON_SPRITE_RAM 0xa000
#ifndef LESSON_SPRITE_TABLE
#define LESSON_SPRITE_TABLE 0xa7f0
#endif

enum
{
    LESSON_BLACK = 0,
    LESSON_WHITE = 1,
    LESSON_RED = 2,
    LESSON_CYAN = 3,
    LESSON_PURPLE = 4,
    LESSON_GREEN = 5,
    LESSON_BLUE = 6,
    LESSON_YELLOW = 7,
    LESSON_ORANGE = 8,
    LESSON_BROWN = 9,
    LESSON_LT_RED = 10,
    LESSON_DARK_GREY = 11,
    LESSON_MED_GREY = 12,
    LESSON_LT_GREEN = 13,
    LESSON_LT_BLUE = 14,
    LESSON_LT_GREY = 15,
};

static void lesson_text_layout(word screen, unsigned long font)
{
    const struct M65TextLayout layout = {screen, 0, 40, 40, 25, 0};
    video_text_set(&layout);
    video_charset_set(font);
    m65_scroll_window(80, 98, 498);
    video_text_origin_set(80, 98);
    vic4.ctrl1 = 0x1b;
    vic4.ctrl2 = 8;
}

static void lesson_begin(void)
{
    m65_take_machine();
    vic4.ctrl_c |= VIC4_CTRLC_VFAST;
    vic4.spr_enable = 0;
    vic4.color_back = 0;
    vic4.color_border = 0;
    memset((byte *)LESSON_SCREEN, 0x20, 1000);
    memset((byte *)LESSON_COLOR, 1, 1000);
    lesson_text_layout(LESSON_SCREEN, LESSON_ROM_FONT);
}

static void lesson_text(word screen, unsigned long font, bool multicolor)
{
    lesson_text_layout(screen, font);
    if (multicolor)
        vic4.ctrl2 = VIC4_CTRL2_COLS40 | VIC4_CTRL2_MULTICOLOR;
}

static inline void lesson_wait_bottom(void)
{
    while (!(vic4_raster_ctrl_read() & 0x80))
        ;
}

static inline void lesson_wait_top(void)
{
    while (vic4_raster_ctrl_read() & 0x80)
        ;
}

static inline void lesson_wait_line(word line)
{
    while (m65_raster_line() >= line)
        ;
    while (m65_raster_line() < line)
        ;
}

static inline void lesson_scroll_x(byte fine)
{
    m65_scroll_window(96, 98, 498);
    m65_scroll_x(80 + 2 * fine);
}

static inline void lesson_scroll_y(byte fine)
{
    m65_scroll_window(vic4.sidebdr_lo, 98, 482);
    m65_scroll_y(90 + 2 * fine);
}

// Keep the PETSCII cursor values used in the original lessons.
static byte lesson_getchx(void)
{
    byte key = controls_key_read();
    switch (key)
    {
    case 0x1d: return 29;
    case 0x9d: return 157;
    case 0x11: return 17;
    case 0x91: return 145;
    }
    return key;
}

static void lesson_hold(void)
{
    for (;;)
        ;
}

static byte lesson_key(void)
{
    byte key;
    do
        key = controls_key_read();
    while (!key);
    return key;
}

static void lesson_sprites(void)
{
    lesson_begin();
    vic4.color_back = LESSON_BLUE;
    m65_sprite_standard();
    video_sprite_table16_set(LESSON_SPRITE_TABLE);
}

// Lessons that print through KERNAL keep the ROM's map and screen layout.
static void lesson_console_sprites(void)
{
    io_select_mega65();
    m65_sprite_standard();
    video_sprite_table16_set(LESSON_SPRITE_TABLE);
}

struct LessonJoystick
{
    signed char x, y;
};

static struct LessonJoystick lesson_joystick(void)
{
    byte input = controls_joystick2();
    struct LessonJoystick joystick = {
        (signed char)((input & CIA_JOY_RIGHT) != 0) - (signed char)((input & CIA_JOY_LEFT) != 0),
        (signed char)((input & CIA_JOY_DOWN) != 0) - (signed char)((input & CIA_JOY_UP) != 0)
    };
    return joystick;
}

static void lesson_sprite_image(byte index, word image)
{
    video_sprite_pointer_write((volatile byte *)LESSON_SPRITE_TABLE, index, image * 64UL);
}

static void lesson_sprite_set(byte index, bool enabled, word x, byte y, word image,
                              byte color, bool multi, bool expand_x, bool expand_y)
{
    lesson_sprite_image(index, image);
    byte flags = (multi ? M65_SPRITE_MULTICOLOR : 0)
               | (expand_x ? M65_SPRITE_EXPAND_X : 0)
               | (expand_y ? M65_SPRITE_EXPAND_Y : 0);
    m65_sprite_configure(index, x, y, color, flags);
    m65_sprite_show(index, enabled);
}

#endif
