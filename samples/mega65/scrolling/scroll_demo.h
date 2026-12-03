#ifndef MEGA65_SCROLL_DEMO_H
#define MEGA65_SCROLL_DEMO_H

#include <mega65/raster.h>
#include <mega65/scrolling.h>
#include <mega65/standalone.h>
#include <mega65/video.h>
#include <string.h>

#define SCROLL_SCREEN 0x5000
#define SCROLL_COLOR 0xd800
#define SCROLL_CHARSET 0x2d000UL
#define SCROLL_BASE_X 64
#define SCROLL_TOP 98
#define SCROLL_BASE_Y 90
#define SCROLL_BOTTOM 498
#define SCROLL_WIDTH 40
#define SCROLL_SIZE 1000

// The program takes over internal RAM and VIC-IV until reset. The linker
// listing must keep code and live data below the screen at $5000.
static bool scroll_demo_init(bool inset_y)
{
    m65_take_machine();

    const struct M65TextLayout layout = {SCROLL_SCREEN, 0, SCROLL_WIDTH, SCROLL_WIDTH, 25, 0};
    if (!video_text_set(&layout) || !video_charset_set(SCROLL_CHARSET))
        return false;
    vic4.ctrl1 = 0x18; // Text, screen enabled, 25 rows. HOTREG is off.
    vic4.ctrl2 = 0x08; // Standard text, 40 columns; fine positions use VIC-IV.
    vic4.ctrl_c |= VIC4_CTRLC_VFAST;
    vic4.spr_enable = 0;
    vic4.color_back = 0;
    vic4.color_border = 0;
    if (!m65_scroll_window(80, SCROLL_TOP, inset_y ? SCROLL_BOTTOM - 8 : SCROLL_BOTTOM) ||
        !video_text_origin_set(SCROLL_BASE_X + 8, SCROLL_TOP))
        return false;

    memset((byte *)SCROLL_SCREEN, 0x20, SCROLL_SIZE);
    memset((byte *)SCROLL_COLOR, 1, SCROLL_SIZE);
    return true;
}

static inline void scroll_fine_x(byte offset)
{
    m65_scroll_x(SCROLL_BASE_X + 2 * offset);
}

static inline void scroll_fine_y(byte offset)
{
    m65_scroll_y(SCROLL_BASE_Y + 2 * offset);
}

static inline void scroll_wait_bottom(void)
{
    while (!(vic4_raster_ctrl_read() & 0x80)) {}
}

static inline void scroll_wait_top(void)
{
    while (vic4_raster_ctrl_read() & 0x80) {}
}

static inline void scroll_wait_line(word line)
{
    while (m65_raster_line() >= line) {}
    while (m65_raster_line() < line) {}
}

#endif
