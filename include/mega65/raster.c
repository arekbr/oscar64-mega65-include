#include "raster.h"
#include "vic4.h"

#define RASTER_IRQ 0x01
#define VIC2_RASTER_HI 0x80
#define HW_IRQ_LO (*(volatile byte *)0xfffe)
#define HW_IRQ_HI (*(volatile byte *)0xffff)

word m65_raster_line(void)
{
    byte high, low;

    do {
        high = vic4_raster_ctrl_read() & VIC2_RASTER_HI;
        low = vic4_raster_low_read();
    } while (high != (vic4_raster_ctrl_read() & VIC2_RASTER_HI));

    return ((word)high << 1) | low;
}

word m65_raster_physical_line(void)
{
    byte high, low;

    do {
        high = vic4.fnraster_hi & VIC4_FNRASTER_HI_MASK;
        low = vic4.fnraster_lo;
    } while (high != (vic4.fnraster_hi & VIC4_FNRASTER_HI_MASK));

    return ((word)high << 8) | low;
}

void m65_raster_wait_frame(void)
{
    while (!(vic4_raster_ctrl_read() & VIC2_RASTER_HI)) {}
    while (vic4_raster_ctrl_read() & VIC2_RASTER_HI) {}
}

void m65_raster_irq_compare(word line)
{
    byte control = vic4_raster_ctrl_read() & (byte)~VIC2_RASTER_HI;
    if (line & 0x100)
        control |= VIC2_RASTER_HI;
    vic4_raster_ctrl_write(control);
    vic4_raster_compare_low(line);
}

void m65_raster_irq_arm(word line)
{
    vic4.intr_enable &= (byte)~RASTER_IRQ;
    m65_raster_irq_compare(line);
    m65_raster_irq_ack();
    vic4.intr_enable |= RASTER_IRQ;
}

void m65_raster_irq_ack(void)
{
    vic4_irq_ack(RASTER_IRQ);
}

void m65_raster_irq_disarm(void)
{
    vic4.intr_enable &= (byte)~RASTER_IRQ;
    m65_raster_irq_ack();
}

word m65_irq_vector_read(void)
{
    byte low = HW_IRQ_LO;
    return low | ((word)HW_IRQ_HI << 8);
}

void m65_irq_vector_write(word handler)
{
    HW_IRQ_LO = (byte)handler;
    HW_IRQ_HI = (byte)(handler >> 8);
}
