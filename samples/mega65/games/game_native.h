#ifndef MEGA65_SAMPLE_GAME_NATIVE_H
#define MEGA65_SAMPLE_GAME_NATIVE_H

#include <mega65/controls.h>
#include <mega65/raster.h>
#include <mega65/sprites.h>
#include <mega65/standalone.h>
#include <mega65/video.h>

#define GAME_SCREEN 0x9000
#define GAME_FONT 0xa000
#define GAME_SPRITE_TABLE 0x94f0

#define vic vic4

// Indices of the shared sixteen-color VIC palette.
enum GameColor {
    VCOL_BLACK, VCOL_WHITE, VCOL_RED, VCOL_CYAN,
    VCOL_PURPLE, VCOL_GREEN, VCOL_BLUE, VCOL_YELLOW,
    VCOL_ORANGE, VCOL_BROWN, VCOL_LT_RED, VCOL_DARK_GREY,
    VCOL_MED_GREY, VCOL_LT_GREEN, VCOL_LT_BLUE, VCOL_LT_GREY,
};

static void game_begin_machine(void)
{
    m65_take_machine();
    cia1.ddra = 0;
    cia1.ddrb = 0;
    while (controls_key_read())
        ;
}

static void game_screen(word address)
{
    vic4.scrnptr_lo = (byte)address;
    vic4.scrnptr_hi = (byte)(address >> 8);
}

static void game_text(word screen, word font, bool multicolor)
{
    struct M65TextLayout layout = { screen, 0, 40, 40, 25, 0 };
    video_text_set(&layout);
    video_charset_set(font);
    vic4_raster_ctrl_write(0x1b);
    vic4.ctrl2 = 8 | (multicolor ? 0x10 : 0);
}

static void game_wait_line(word line)
{
    while (m65_raster_line() >= line)
        ;
    while (m65_raster_line() < line)
        ;
}

static sbyte joyx[1], joyy[1];
static bool joyb[1];

// Original examples call their first local joystick slot 0. CIA1 port A
// is physical port 2 on both machines.
static void joy_poll(byte slot)
{
    byte pressed = controls_joystick2();
    joyx[slot] = (pressed & CIA_JOY_LEFT) ? -1 : (pressed & CIA_JOY_RIGHT) != 0;
    joyy[slot] = (pressed & CIA_JOY_UP) ? -1 : (pressed & CIA_JOY_DOWN) != 0;
    joyb[slot] = (pressed & CIA_JOY_FIRE) != 0;
}

static word sprite_base;
static byte first_sprite_image;

static void game_sprites(word sprite_address, byte first_image)
{
    sprite_base = sprite_address;
    first_sprite_image = first_image;
    m65_sprite_standard();
    video_sprite_table16_set(GAME_SPRITE_TABLE);
}

static void spr_image(byte index, byte image)
{
    word address = sprite_base + ((word)(image - first_sprite_image) << 6);
    video_sprite_pointer_write((volatile byte *)GAME_SPRITE_TABLE, index, address);
}

static void spr_show(byte index, bool enabled)
{
    m65_sprite_show(index, enabled);
}

static void spr_move(byte index, word x, word y)
{
    m65_sprite_move(index, x & 0x01ff, (byte)y);
}

static void spr_color(byte index, byte color)
{
    vic4.spr_color[index] = color;
}

static void spr_set(byte index, bool show, word x, word y, byte image,
                    byte color, bool multi, bool expand_x, bool expand_y)
{
    byte flags = 0;
    if (multi)
        flags |= M65_SPRITE_MULTICOLOR;
    if (expand_x)
        flags |= M65_SPRITE_EXPAND_X;
    if (expand_y)
        flags |= M65_SPRITE_EXPAND_Y;
    spr_image(index, image);
    m65_sprite_configure(index, x & 0x01ff, (byte)y, color, flags);
    spr_show(index, show);
}

#endif
