#include <mega65/kernal.h>
#include <mega65/raster.h>

#define RESULT ((volatile byte *)0x1600)
#define IRQ_COUNT (*(volatile byte *)0x1630)
#define IRQ_STUB ((volatile byte *)0x1631)
#define ASSET_SIZE 313

static volatile byte vectors[56];
__zeropage static volatile word zp_guard;

static void read_vectors(void)
{
    __asm {
        php
        sei
        sec
        ldx #<vectors
        ldy #>vectors
        jsr $ff8d
        plp
    }
}

static void write_vectors(void)
{
    __asm {
        php
        sei
        clc
        ldx #<vectors
        ldy #>vectors
        jsr $ff8d
        plp
    }
}

static bool default_channels(void)
{
    return (byte)__asm {
        jsr $ff41
        lda #0
        cpx #0
        bne .done
        cpy #3
        bne .done
        lda #1
    .done:
        sta accu
    };
}

static byte read_asset(byte *data, word capacity, word *length)
{
    return m65_kernal_read_seq(8, 2, "ASSET,S,R", data, capacity, length);
}

int main(void)
{
    byte data[ASSET_SIZE + 2];
    word size;
    word computed = 0;
    word expected = 0;
    volatile word guard = 0x157b;
    byte mismatches = 0;

    // Chain the editor's IRQ to check that it runs while the probe is active.
    read_vectors();
    byte original_low = vectors[0];
    byte original_high = vectors[1];
    IRQ_COUNT = 0;
    zp_guard = 0xa53c;
    IRQ_STUB[0] = 0xee; // INC $1630
    IRQ_STUB[1] = 0x30;
    IRQ_STUB[2] = 0x16;
    IRQ_STUB[3] = 0x4c; // JMP to the KERNAL's original IIRQ
    IRQ_STUB[4] = original_low;
    IRQ_STUB[5] = original_high;
    vectors[0] = 0x31;
    vectors[1] = 0x16;
    write_vectors();

    data[0] = 0x12;
    data[ASSET_SIZE + 1] = 0xe7;
    RESULT[16] = m65_kernal_read_seq(30, 2, "ASSET,S,R", data + 1, ASSET_SIZE, &size);
    RESULT[17] = size == 0;
    RESULT[18] = default_channels();
    RESULT[1] = m65_kernal_read_seq(8, 2, "ABSENT,S,R", data + 1, ASSET_SIZE, &size);
    RESULT[2] = size == 0;
    RESULT[3] = default_channels();
    RESULT[4] = read_asset(data + 1, ASSET_SIZE, &size);
    RESULT[5] = size == ASSET_SIZE;
    for (word i = 0; i < ASSET_SIZE; ++i)
    {
        byte want = (byte)(i * 17);
        if (data[i + 1] != want && mismatches != 0xff)
            ++mismatches;
        expected += want;
        computed += data[i + 1];
    }
    RESULT[6] = mismatches;
    RESULT[7] = computed == expected;
    RESULT[8] = data[0] == 0x12 && data[ASSET_SIZE + 1] == 0xe7;
    data[4] = 0x71;
    RESULT[9] = read_asset(data + 1, 3, &size);
    RESULT[10] = size == 3 && data[4] == 0x71;
    RESULT[11] = default_channels();
    m65_raster_wait_frame();
    m65_raster_wait_frame();
    RESULT[12] = guard == 0x157b;
    RESULT[13] = IRQ_COUNT;
    vectors[0] = original_low;
    vectors[1] = original_high;
    write_vectors();
    read_vectors();
    RESULT[14] = vectors[0] == original_low && vectors[1] == original_high;
    RESULT[15] = zp_guard == 0xa53c;
    const char *label = "P6 DISK DONE";
    while (*label)
        m65_kernal_put(*label++);
    m65_kernal_put(13);
    ++RESULT[0];
    return 0;
}
