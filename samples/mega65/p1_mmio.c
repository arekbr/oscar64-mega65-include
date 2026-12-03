#include <mega65/dmagic.h>
#include <mega65/io.h>
#include <mega65/vic4.h>

#define MMIO_BYTE(address) (*(volatile byte *)(address))
#define JOB_OPTIONS 0x1640
#define JOB (*(struct DMAJobF018B *)(JOB_OPTIONS + 2))

// Keep the two guard bytes and the read-back area in available bank 0 RAM.
// This program owns the I/O personality and the DMA controller until reset.
int main(void)
{
    io_select_c64();
#ifndef OMIT_UNLOCK
    io_select_mega65();
#endif
    vic4.color_border = 0xa5;

    MMIO_BYTE(0x1680) = 0x12;
    MMIO_BYTE(0x1681) = 0x11;
    MMIO_BYTE(0x1682) = 0x22;
    MMIO_BYTE(0x1683) = 0x33;
    MMIO_BYTE(0x1684) = 0x44;
    MMIO_BYTE(0x1685) = 0x34;

    MMIO_BYTE(JOB_OPTIONS) = DMA_OPT_F018B;
    MMIO_BYTE(JOB_OPTIONS + 1) = DMA_OPT_END;
    JOB.command = DMA_CMD_FILL;
    JOB.count = 4;
    JOB.src = 0xa6;
    JOB.src_bank = 0;
    JOB.dst = 0x1681;
    JOB.dst_bank = 0;
    JOB.sub_command = DMA_SUB_DST_LINEAR;
    JOB.modulo = 0;
#ifndef OMIT_TRIGGER
    dmagic_start_enhanced(JOB_OPTIONS);
#endif

    MMIO_BYTE(0x1601) = vic4.color_border;
    MMIO_BYTE(0x1602) = MMIO_BYTE(0x1680);
    MMIO_BYTE(0x1603) = MMIO_BYTE(0x1681);
    MMIO_BYTE(0x1604) = MMIO_BYTE(0x1682);
    MMIO_BYTE(0x1605) = MMIO_BYTE(0x1683);
    MMIO_BYTE(0x1606) = MMIO_BYTE(0x1684);
    MMIO_BYTE(0x1607) = MMIO_BYTE(0x1685);
    MMIO_BYTE(0x1600) = 0x5a;
    for (;;)
        ;
}
