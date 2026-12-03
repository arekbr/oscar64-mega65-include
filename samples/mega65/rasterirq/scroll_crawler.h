#ifndef MEGA65_SCROLL_CRAWLER_H
#define MEGA65_SCROLL_CRAWLER_H

#include <mega65/raster.h>
#include "../scrolling/scroll_demo.h"

#define CRAWLER_ROW 24
#define CRAWLER_START (SCROLL_TOP / 2 + CRAWLER_ROW * 8)
#define CRAWLER_END (SCROLL_BOTTOM / 2)
#define CRAWLER_RASTER_IRQ 0x01

static const char *crawler_text;
static word crawler_length;
static word crawler_index;
static volatile byte crawler_phase;
static volatile byte crawler_frames;
static bool crawler_active;

static void crawler_copy_row(void)
{
    volatile byte *row = (volatile byte *)(SCROLL_SCREEN + 40 * CRAWLER_ROW);
    word source = crawler_index;
    for (byte i = 0; i < 40; ++i) {
        row[i] = crawler_text[source++];
        if (source == crawler_length)
            source = 0;
    }
}

static void crawler_step(void)
{
    crawler_phase = (crawler_phase + 1) & 7;
    if (!crawler_phase) {
        if (++crawler_index == crawler_length)
            crawler_index = 0;
        crawler_copy_row();
    }
}

__hwinterrupt static void crawler_irq(void)
{
    __asm { cld }
    if (!(vic4_irq_status() & CRAWLER_RASTER_IRQ))
        return;

    m65_raster_irq_ack();
    if (crawler_active) {
        scroll_fine_x(4);
        m65_raster_irq_compare(CRAWLER_START);
#ifdef M65_AUTOCRAWLER
        crawler_step();
#endif
        ++crawler_frames;
    } else {
        scroll_fine_x(7 - crawler_phase);
        m65_raster_irq_compare(CRAWLER_END);
    }
    crawler_active = !crawler_active;
}

static int run_scroll_crawler(const char *text, word length)
{
    if (!scroll_demo_init(false))
        return 1;
    vic4.color_back = 6;
    vic4.color_border = 14;
    memset((byte *)SCROLL_COLOR, 14, SCROLL_SIZE);
    crawler_text = text;
    crawler_length = length;
    crawler_copy_row();

    m65_irq_vector_write((word)crawler_irq);
    m65_raster_irq_arm(CRAWLER_START);
    __asm { cli }
#ifdef M65_AUTOCRAWLER
    for (;;) {}
#else
    for (;;) {
        byte frame = crawler_frames;
        while (frame == crawler_frames) {}
        crawler_step();
    }
#endif
}

#endif
