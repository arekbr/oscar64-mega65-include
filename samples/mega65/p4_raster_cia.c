#include <mega65/cia_timer.h>
#include <mega65/io.h>
#include <mega65/raster.h>
#include <mega65/vic4.h>

#define RESULT ((volatile byte *)0x1600)
#define CPU_PORT_DDR (*(volatile byte *)0)
#define CPU_PORT (*(volatile byte *)1)
#define RASTER_IRQ 0x01
#define DISPLAY_ENABLE 0x10
#define FIRST_LINE 40
#define SECOND_LINE 150
#define TIMER_LATCH 1200
#define FRAME_COUNT 8

static volatile byte top_hits, bottom_hits, second_band, ack_pending;
static volatile word timer_hits;
static volatile word timer_irq_line;

// Own the raw vector and all interrupt sources in this standalone sample.
// Each enabled source acknowledges itself, even when both arrive together.
__hwinterrupt void irq(void)
{
    __asm { cld }
    if (vic4_irq_status() & vic4.intr_enable & RASTER_IRQ) {
#ifndef P4_NO_ACK
        m65_raster_irq_ack();
#endif
        if (vic4_irq_status() & RASTER_IRQ) {
            ack_pending = 1;
            // Keep the broken variant observable without an interrupt storm.
            vic4.intr_enable &= (byte)~RASTER_IRQ;
        }
        if (second_band) {
            vic4.color_border = 5;
            ++bottom_hits;
            m65_raster_irq_compare(FIRST_LINE);
        } else {
            vic4.color_border = 2;
            ++top_hits;
            m65_raster_irq_compare(SECOND_LINE);
        }
        second_band ^= 1;
    }

    if (cia_icr_read(cia1) & CIA_ICR_TA) {
        ++timer_hits;
        timer_irq_line = m65_raster_physical_line();
        RESULT[10] = 0x80; // A separate CIA1 write observed by the mainline.
    }
}

// Xemu's pixel readback probes the rendered border in each raster band.
static byte pixel_colour(word y)
{
    byte red, green;
    vic4.debug_7d[0] = 48;
    vic4.debug_7d[1] = (byte)y;
    vic4.debug_7d[2] = (byte)(y >> 4) & 0xf0;
    m65_raster_wait_frame();
    m65_raster_wait_frame();
    vic4.bitpbank = (vic4.bitpbank & 0x3f) | 0x40;
    red = vic4.debug_7d[0];
    vic4.bitpbank = (vic4.bitpbank & 0x3f) | 0x80;
    green = vic4.debug_7d[0];
    if (red > green)
        return 2;
    if (green > red)
        return 5;
    return 0;
}

int main(void)
{
    byte state, original_vic_mask, original_compare_mode;
    word original_vector, timer_now, timer_sample, one_shot_hits;

    __asm { sei }
    io_select_mega65();
    CPU_PORT_DDR |= 7;
    CPU_PORT = (CPU_PORT & 0xf8) | 5;
    vic4.ctrl_a &= (byte)~(VIC3_CTRLA_ROMA | VIC3_CTRLA_ROME |
                          VIC3_CTRLA_CRAM2K);
    original_vector = m65_irq_vector_read();
    original_vic_mask = vic4.intr_enable;
    original_compare_mode = vic4.rascmp_hi;
    m65_irq_vector_write((word)irq);
    state = m65_irq_vector_read() == (word)irq;
    vic4.intr_enable = 0;
    vic4_irq_ack(0x0f);
    cia_icr_write_mask(cia1, 0x1f);
    cia_icr_write_mask(cia2, 0x1f);
    cia_icr_read(cia1);
    cia_icr_read(cia2);
#ifdef P4_NTSC
    vic4.rasline0 |= VIC4_RASLINE0_NTSC;
#else
    vic4.rasline0 &= (byte)~VIC4_RASLINE0_NTSC;
#endif
    // Select programmable palette bank 0 and use the border for both bands.
    vic4.ctrl_a |= VIC3_CTRLA_PAL;
    vic4.palsel = 0;
    vic4_palette.red[2] = 0xff;
    vic4_palette.green[2] = 0;
    vic4_palette.red[5] = 0;
    vic4_palette.green[5] = 0xff;
    vic4_palette.red[6] = 0;
    vic4_palette.green[6] = 0;
    vic4_palette.blue[6] = 0xff;
    vic4_raster_ctrl_write(vic4_raster_ctrl_read() & (byte)~DISPLAY_ENABLE);
    vic4.color_border = 6;
    m65_raster_wait_frame();
    m65_raster_wait_frame();

    top_hits = bottom_hits = second_band = ack_pending = 0;
    timer_hits = 0;
    RESULT[10] = 0;
#ifdef P4_BAD_COMPARE
    m65_raster_irq_arm(511);
#else
    m65_raster_irq_arm(FIRST_LINE);
#endif
#ifdef P4_NO_RASTER
    vic4.intr_enable &= (byte)~RASTER_IRQ;
#endif
    cia_icr_write_mask(cia1, CIA_ICR_SET | CIA_ICR_TA);
    m65_cia_timer_a_start(&cia1, TIMER_LATCH, false);
    timer_sample = m65_cia_timer_a_read(&cia1);

    // Check an IRQ return while foreground A/X/Y, carry, decimal and the
    // compiler's ZP accumulator contain known patterns. The CIA handler
    // samples the physical raster through a C call which uses this pair.
    __asm volatile {
        lda accu
        pha
        lda accu + 1
        pha
        lda #$69
        sta accu
        lda #$87
        sta accu + 1
        ldx #$34
        ldy #$56
        lda #$12
        sec
        sed
        cli
    await_irq:
        bit $160a
        bpl await_irq
        php
        sei
        sta $160b
        stx $160c
        sty $160d
        pla
        sta $160e
        cld
        lda accu
        sta $160f
        lda accu + 1
        sta $1610
        pla
        sta accu + 1
        pla
        sta accu
    }

    __asm { cli }
    for (byte i = 0; i < FRAME_COUNT; ++i)
        m65_raster_wait_frame();
    __asm { sei }
    RESULT[2] = top_hits;
    RESULT[3] = bottom_hits;
    timer_now = timer_hits;
    RESULT[4] = timer_now < 255 ? (byte)timer_now : 255;
    __asm { cli }

    RESULT[5] = pixel_colour(192) | (pixel_colour(400) << 4);

    // Verify that the counter stops in one-shot mode and raises just one
    // additional CIA interrupt while the raster interrupts remain active.
    __asm { sei }
    m65_cia_timer_a_stop(&cia1);
    cia_icr_read(cia1);
    one_shot_hits = timer_hits;
    m65_cia_timer_a_start(&cia1, TIMER_LATCH, true);
    __asm { cli }
    m65_raster_wait_frame();
    m65_raster_wait_frame();
    __asm { sei }
    if (!(cia1.cra & CIA_CR_START) && timer_hits == one_shot_hits + 1 &&
        timer_irq_line > 0 && timer_irq_line < 512)
        state |= 0x02;
    if (timer_sample && timer_sample <= TIMER_LATCH)
        state |= 0x04;
    if (ack_pending)
        state |= 0x08;
    if (vic4.rasline0 & VIC4_RASLINE0_NTSC)
        state |= 0x10;
    if (RESULT[10] == 0x80 && RESULT[11] == 0x12 && RESULT[12] == 0x34 &&
        RESULT[13] == 0x56 && (RESULT[14] & 0x0d) == 0x09 &&
        RESULT[15] == 0x69 && RESULT[16] == 0x87)
        state |= 0x20;

    // Capture actual low and high raster intervals, including a PAL/NTSC
    // discriminator based on the physical last line, not just the select bit.
    while (m65_raster_line() < 256) {}
    word largest = 0;
    word physical;
    do {
        physical = m65_raster_physical_line();
        if (physical > largest)
            largest = physical;
    } while (physical >= 512);
    RESULT[6] = (byte)largest;
    RESULT[7] = (byte)(largest >> 8);

    cia_icr_write_mask(cia1, CIA_ICR_TA);
    cia_icr_read(cia1);
    m65_cia_timer_a_stop(&cia1);
    m65_raster_irq_disarm();
    vic4.rascmp_hi = original_compare_mode;
    vic4.intr_enable = original_vic_mask;
    m65_irq_vector_write(original_vector);
    if (m65_irq_vector_read() == original_vector)
        state |= 0x40;

    RESULT[1] = state;
    RESULT[0] = 0x5a;
    for (;;) {}
}
