#define CART_WINDOW 0x7000
#define CART_BANKS 1
#include "console.h"

#pragma region(main, 0x2080, 0x6000, , , {code, data, bss, heap, stack})
#pragma overlay(cart1, 1)
#pragma section(copied, 0)
#pragma region(copiedram, 0x7000, 0x8000, , 1, {copied})
#pragma code(copied)
__noinline void print1(void)
{
	cartridge_text(p"This is first bank", 1);
	m65_kernal_put(13);
}
#pragma code(code)

int main(void)
{
    io_select_mega65();
    m65_kernal_put(147);
    cartridge_text("HELLO WORLD", 7);
    m65_kernal_put(13);
    cartridge_bank(1);
    print1();
    cartridge_text("FINAL WORDS", 14);
    m65_kernal_put(13);
    *(volatile byte *)0x1600 = 0x5a;
    for (;;) {}
    return 0;
}
