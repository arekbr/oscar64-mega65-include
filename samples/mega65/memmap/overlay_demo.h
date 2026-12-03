#include <mega65/kernal.h>
#include <mega65/lzo.h>
#include <stdio.h>
#include <string.h>

#pragma region(main, 0x2080, 0x8000, , , {code, data, bss, heap, stack})

#ifdef OVERLAY_LZO
#pragma overlay(ovl1, 1, lzo)
#pragma overlay(ovl2, 2, lzo)
#pragma overlay(ovl3, 3, lzo)
#pragma overlay(ovl4, 4, lzo)
#pragma overlay(ovl5, 5, lzo)
#pragma overlay(ovl6, 6, lzo)
#else
#pragma overlay(ovl1, 1)
#pragma overlay(ovl2, 2)
#pragma overlay(ovl3, 3)
#pragma overlay(ovl4, 4)
#pragma overlay(ovl5, 5)
#pragma overlay(ovl6, 6)
#endif

#pragma section(bcode1, 0)
#pragma section(bdata1, 0)
#pragma region(bank1, 0x8000, 0x8400, , 1, {bcode1, bdata1})
#pragma section(bcode2, 0)
#pragma section(bdata2, 0)
#pragma region(bank2, 0x8000, 0x8400, , 2, {bcode2, bdata2})
#pragma section(bcode3, 0)
#pragma section(bdata3, 0)
#pragma region(bank3, 0x8000, 0x8400, , 3, {bcode3, bdata3})
#pragma section(bcode4, 0)
#pragma section(bdata4, 0)
#pragma region(bank4, 0x8000, 0x8400, , 4, {bcode4, bdata4})
#pragma section(bcode5, 0)
#pragma section(bdata5, 0)
#pragma region(bank5, 0x8000, 0x8400, , 5, {bcode5, bdata5})
#pragma section(bcode6, 0)
#pragma section(bdata6, 0)
#pragma region(bank6, 0x8000, 0x8400, , 6, {bcode6, bdata6})

#pragma code(bcode1)
#pragma data(bdata1)
static __noinline byte first(byte value)
{
    puts("THIS IS FIRST OVERLAY\n");
    return value ^ 0x11;
}

#pragma code(bcode2)
#pragma data(bdata2)
static __noinline byte second(byte value)
{
    puts("THIS IS SECOND OVERLAY\n");
    return value ^ 0x22;
}

#pragma code(bcode3)
#pragma data(bdata3)
static __noinline byte third(byte value)
{
    puts("THIS IS THIRD OVERLAY\n");
    return value ^ 0x33;
}

#pragma code(bcode4)
#pragma data(bdata4)
static __noinline byte fourth(byte value)
{
    puts("THIS IS FOURTH OVERLAY\n");
    return value ^ 0x44;
}

#pragma code(bcode5)
#pragma data(bdata5)
static __noinline byte fifth(byte value)
{
    puts("THIS IS FIFTH OVERLAY\n");
    return value ^ 0x55;
}

#pragma code(bcode6)
#pragma data(bdata6)
static __noinline byte sixth(byte value)
{
    puts("THIS IS SIXTH OVERLAY\n");
    return value ^ 0x66;
}

#pragma code(code)
#pragma data(data)

#define WINDOW ((byte *)0x8000)
#define WINDOW_SIZE 1024

static byte packed[WINDOW_SIZE + 12];
static volatile byte overlay_results[6];
static byte (*const run_overlay[])(byte) = { first, second, third, fourth, fifth, sixth };

static bool load_overlay(const char *name)
{
    word size;
    if (m65_kernal_read_file(8, 2, name, packed, sizeof(packed), &size)
        || size < 3 || packed[0] != 0 || packed[1] != 0x80)
        return false;

#ifdef OVERLAY_LZO
    word expanded;
    return m65_lzo_expand_bounded(packed + 2, size - 2, WINDOW, WINDOW_SIZE, &expanded) == size - 2;
#else
    if (size - 2 > WINDOW_SIZE)
        return false;
    memcpy(WINDOW, packed + 2, size - 2);
    return true;
#endif
}

int main(void)
{
    char name[] = "OVL1,P,R";
    byte value = 0xa5;
    for (byte i = 0; i < 6; ++i)
    {
        name[3] = 0x31 + i;
        if (!load_overlay(name))
        {
            printf("CANNOT LOAD OVL%u\n", i + 1);
            return 1;
        }
        value = run_overlay[i](value);
        overlay_results[i] = value;
    }
    return 0;
}
