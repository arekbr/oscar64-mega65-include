#include <stdio.h>
#include "../../../tutorials/clock.h"

#define MATH_STATUS     (*(volatile byte *)0xd70f)
#define MATH_DIVIDE     ((volatile const byte *)0xd768)
#define MATH_INPUT_A    ((volatile byte *)0xd770)
#define MATH_INPUT_B    ((volatile byte *)0xd774)
#define MATH_MULTIPLY   ((volatile const byte *)0xd778)
#define DIV_BUSY        0x80
#define MUL_BUSY        0x40
#define SAMPLES         128

struct Wide
{
    unsigned long low;
    unsigned long high;
};

static void write32(volatile byte *registers, unsigned long value)
{
    registers[0] = (byte)value;
    registers[1] = (byte)(value >> 8);
    registers[2] = (byte)(value >> 16);
    registers[3] = (byte)(value >> 24);
}

static unsigned long read32(volatile const byte *registers)
{
    return (unsigned long)registers[0]
         | (unsigned long)registers[1] << 8
         | (unsigned long)registers[2] << 16
         | (unsigned long)registers[3] << 24;
}

static void hardware_product(unsigned long a, unsigned long b, struct Wide *result)
{
    write32(MATH_INPUT_A, a);
    write32(MATH_INPUT_B, b);
    while (MATH_STATUS & MUL_BUSY)
        ;
    result->low = read32(MATH_MULTIPLY);
    result->high = read32(MATH_MULTIPLY + 4);
}

static bool hardware_quotient(unsigned long numerator, unsigned long denominator,
                              struct Wide *result)
{
    // Reject zero before any MMIO so the caller's prior result is preserved.
    if (!denominator)
        return false;
    write32(MATH_INPUT_A, numerator);
    write32(MATH_INPUT_B, denominator);
    while (MATH_STATUS & DIV_BUSY)
        ;
    // Unsigned Q32.32: high word is the whole part, low word is the fraction.
    result->low = read32(MATH_DIVIDE);
    result->high = read32(MATH_DIVIDE + 4);
    return true;
}

static void software_product(unsigned long a, unsigned long b, struct Wide *result)
{
    // Independently compute the same 64-bit result from two 32-bit halves.
    unsigned long upper_a = 0, low = 0, high = 0;
    while (b)
    {
        if (b & 1)
        {
            unsigned long next = low + a;
            high += upper_a + (next < low);
            low = next;
        }
        upper_a = (upper_a << 1) | (a >> 31);
        a <<= 1;
        b >>= 1;
    }
    result->low = low;
    result->high = high;
}

static volatile unsigned long first_operand = 0xfedcba98UL;
static volatile unsigned long second_operand = 0x87654321UL;

int main(void)
{
    unsigned long a0 = first_operand;
    unsigned long b0 = second_operand;
    struct Wide product, quotient, value;

    __asm { sei }
    io_select_mega65();
    byte old_speed = vic4.ctrl_c;
    vic4.ctrl_c = old_speed | VIC4_CTRLC_VFAST;
    hardware_product(a0, b0, &product);
    bool divided = hardware_quotient(7UL, 3UL, &quotient);
    bool rejected_zero = !hardware_quotient(7UL, 0UL, &quotient);

    unsigned long hw_low = 0, hw_high = 0;
    unsigned long start = lesson_clock();
    for (byte i = 0; i < SAMPLES; ++i)
    {
        hardware_product(a0 + i, b0 - i, &value);
        hw_low ^= value.low;
        hw_high ^= value.high;
    }
    unsigned long hw_ticks = start - lesson_clock();

    unsigned long sw_low = 0, sw_high = 0;
    start = lesson_clock();
    for (byte i = 0; i < SAMPLES; ++i)
    {
        software_product(a0 + i, b0 - i, &value);
        sw_low ^= value.low;
        sw_high ^= value.high;
    }
    unsigned long sw_ticks = start - lesson_clock();
    vic4.ctrl_c = old_speed;
    __asm { cli }

    bool pass = product.low == 0x6541d598UL && product.high == 0x86cb3650UL
             && divided && rejected_zero
             && quotient.low == 0x55555555UL && quotient.high == 2UL
             && hw_low == sw_low && hw_high == sw_high;
    printf("\nMEGA65 HARDWARE MATH\n");
    printf("32X32        $%08lX%08lX\n", product.high, product.low);
    printf("7/3 Q32.32  $%08lX.%08lX\n", quotient.high, quotient.low);
    printf("DIV BY ZERO  %s\n", rejected_zero ? "REJECTED" : "FAIL");
    printf("CHECKSUM     $%08lX%08lX\n", hw_high, hw_low);
    printf("%u PRODUCTS, CIA TICKS\n", SAMPLES);
    printf("HARDWARE     %lu\nSOFTWARE     %lu\n", hw_ticks, sw_ticks);
    printf("MATH CHECK   %s\n", pass ? "PASS" : "FAIL");
    return !pass;
}
