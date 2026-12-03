#include <stdio.h>
#include <mega65/dma_memory.h>
#include <mega65/io.h>

// Sample offsets stored as delta words. The first LDQ reads both sides
// of the $08200000 boundary. The destination deliberately uses a different bank.
#define ATTIC_DELTAS  0x081ffffeUL
#define ATTIC_OUTPUT  0x08210082UL
#define START_OFFSET  0xfffffff0UL
#define RECORDS       4
#define GUARD         0xa5
#define GUARDED_SIZE  (sizeof(unsigned long) * RECORDS + 2)

static const unsigned long deltas[RECORDS] = {
    0x00000015UL, 0x0000fffaUL, 0x01000002UL, 0xff000005UL
};
static const unsigned long expected[RECORDS] = {
    0x00000005UL, 0x0000ffffUL, 0x01010001UL, 0x00010006UL
};

__zeropage static volatile unsigned long source_address;
__zeropage static volatile unsigned long output_address;
static volatile unsigned long sample_offset;

static byte guarded_output[GUARDED_SIZE];
static unsigned long original[RECORDS];

__noinline static void decode_one(void)
{
    // BASIC 65 SYS and the Oscar64 runtime use base page zero. The raw
    // opcodes borrow A/X/Y/Z as the 32-bit Q register and restore them.
    __asm volatile {
        php
        sei
        cld
        pha
        txa
        pha
        tya
        pha
        byt $db                     // PHZ
        byt $a3, $00                // LDZ #0 for the indexed far load
        byt $42, $42, $ea, $b2, <source_address // LDQ [source_address],Z
        clc
#ifndef FAR_CPU_SKIP_ADD
        byt $42, $42, $6d, <sample_offset, >sample_offset // ADCQ sample_offset
#endif
        // Unlike LDQ, STQ [base page] uses the unindexed address.
        byt $42, $42, $ea, $92, <output_address // STQ [output_address]
        byt $42, $42, $8d, <sample_offset, >sample_offset // STQ sample_offset
        byt $fb                     // PLZ
        pla
        tay
        pla
        tax
        pla
        plp
    }
}

static unsigned long output_record(byte index)
{
    const byte *record = guarded_output + 1 + index * 4;
    return (unsigned long)record[0]
         | (unsigned long)record[1] << 8
         | (unsigned long)record[2] << 16
         | (unsigned long)record[3] << 24;
}

static bool decode_block(void)
{
    // DMA only prepares and reads back the fixtures. The per-record
    // far reads, arithmetic, and far writes are performed by the CPU.
    if (!dma_memory_copy(ATTIC_DELTAS, (word)deltas, sizeof(deltas)) ||
        !dma_memory_fill(ATTIC_OUTPUT - 1, GUARD, GUARDED_SIZE))
        return false;

    source_address = ATTIC_DELTAS;
    output_address = ATTIC_OUTPUT;
    sample_offset = START_OFFSET;
    for (byte i = 0; i < RECORDS; ++i)
    {
        decode_one();
        source_address += sizeof(unsigned long);
        output_address += sizeof(unsigned long);
    }

    return dma_memory_copy((word)guarded_output, ATTIC_OUTPUT - 1, GUARDED_SIZE)
        && dma_memory_copy((word)original, ATTIC_DELTAS, sizeof(original));
}

int main(void)
{
    io_select_mega65();
    __asm { sei }
    bool copied = decode_block();
    __asm { cli }

    bool guards = copied && guarded_output[0] == GUARD &&
                  guarded_output[GUARDED_SIZE - 1] == GUARD;
    bool source_intact = copied;
    bool pass = guards;

    printf("\n45GS02 FAR MEMORY AND QUAD ARITHMETIC\n");
    printf("ATTIC SOURCE $%08lX  OUTPUT $%08lX\n", ATTIC_DELTAS, ATTIC_OUTPUT);
    printf("INITIAL OFFSET $%08lX\n", START_OFFSET);
    printf("RECORD          DELTA       SAMPLE OFFSET\n");
    for (byte i = 0; i < RECORDS; ++i)
    {
        unsigned long value = output_record(i);
        if (original[i] != deltas[i])
            source_intact = false;
        if (value != expected[i])
            pass = false;
        printf("  %u          $%08lX       $%08lX\n", i + 1, original[i], value);
    }
    printf("GUARD BYTES  %s\n", guards ? "INTACT" : "FAIL");
    printf("SOURCE WORDS %s\n", source_intact ? "INTACT" : "FAIL");
    printf("FAR CPU CHECK %s\n", pass && source_intact ? "PASS" : "FAIL");
    return !(pass && source_intact);
}
